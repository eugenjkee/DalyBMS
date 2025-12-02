#include "HardwareSerial.h"
#include "DalyBMS.h"

static DalyBMS* g_bms = nullptr;

// Scan callback
class ScanCallback : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) {
    if (!g_bms || g_bms->found) return;
    
    String name = dev->haveName() ? String(dev->getName().c_str()) : "";
    String addr = String(dev->getAddress().toString().c_str());
        
    if (name.indexOf(g_bms->bmsName) >= 0) {
      NimBLEDevice::getScan()->stop();
      g_bms->device = dev;
      g_bms->found = true;
    }
  }
};

// Client callback
class ClientCallback : public NimBLEClientCallbacks {
  void onConnect(NimBLEClient* c) {
    if (g_bms) g_bms->connected = true;
  }
  
  void onDisconnect(NimBLEClient* c) {
    if (g_bms) {
      g_bms->connected = false;
      g_bms->found = false;
    }
  }
};

DalyBMS::DalyBMS(const char* name) : bmsName(name) {
  g_bms = this;
}

void DalyBMS::begin() {
  NimBLEDevice::init("");
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  
  delay(1000);
  
  client = NimBLEDevice::createClient();
  client->setClientCallbacks(new ClientCallback(), false);
  
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCallback(), false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(99);
  scan->start(10, false);
}

void DalyBMS::loop() {
  if (found && !connected && device) {
    if (!tryConnect()) {
      delay(5000);
    }
    found = false;
  }
  
  // Request data
  if (connected && millis() - lastReq > 5000) {
    requestData();
    lastReq = millis();
  }
}

void DalyBMS::requestData() {
  sendCmd(0x90, 0x7D); // Voltage, Current, SOC
  delay(100);
  sendCmd(0x91, 0x7E); // Min/max voltages
  delay(100);
  sendCmd(0x92, 0x7F); // Temp
  delay(100);
  sendCmd(0x93, 0x80); // Capacity
}

bool DalyBMS::tryConnect() {
  if (!client || !device) return false;
  if (!client->connect(device)) return false;
  
  delay(300);

  auto svc = client->getService("0000fff0-0000-1000-8000-00805f9b34fb");
  if (!svc) {
    client->disconnect();
    return false;
  }
  
  rxChar = svc->getCharacteristic("0000fff1-0000-1000-8000-00805f9b34fb");
  txChar = svc->getCharacteristic("0000fff2-0000-1000-8000-00805f9b34fb");
  
  if (!txChar || !rxChar) {
    client->disconnect();
    return false;
  }
  
  if (rxChar->canNotify()) {
    bool subscribed = rxChar->subscribe(true, [](NimBLERemoteCharacteristic* c, uint8_t* d, size_t len, bool n) {
      if (g_bms) g_bms->parse(d, len);
    });
    
    if (!subscribed) {
      client->disconnect();
      return false;
    }
  }
  
  connected = true;
  return true;
}

void DalyBMS::sendCmd(uint8_t cmd, uint8_t hash) {
  if (!connected || !txChar) return;
  
  uint8_t buf[13] = {0xA5, 0x40, cmd, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, hash};
  txChar->writeValue(buf, 13, false);
}

void DalyBMS::parse(uint8_t* d, size_t len) {
  if (len < 4) return;
  
  int offset = 0;
  for (int i = 0; i < len; i++) {
    if (d[i] == 0xA5) {
      offset = i;
      break;
    }
  }
  
  if (offset + 4 > len) return;
  
  uint8_t* packet = d + offset;
  uint8_t cmd = packet[2];
  
  switch(cmd) {
    case 0x90: // Voltage, Current, SOC
      if (len >= offset + 13) {
        uint16_t voltageRaw = (packet[4] << 8) | packet[5];
        data.voltage = (voltageRaw / 100.0) * 10;
        
        uint16_t currentRaw = (packet[8] << 8) | packet[9];
        data.current = ((int32_t)currentRaw - 30000) / 10.0;
        
        uint16_t socRaw = (packet[10] << 8) | packet[11];
        data.soc = socRaw / 10.0;
      }
      break;
      
    case 0x91: // Min/Max voltages
      if (len >= offset + 13) {
        data.maxCellV = ((packet[4] << 8) | packet[5]) / 1000.0;
        data.minCellV = ((packet[7] << 8) | packet[8]) / 1000.0;
      }
      break;
      
    case 0x92: // Temp
      if (len >= offset + 7) {
        data.temp = packet[4] - 40;
      }
      break;
      
    case 0x93: // Capacity
      if (len >= offset + 12) {
        uint32_t capacityRaw = ((uint32_t)packet[9] << 16) | 
                               ((uint32_t)packet[10] << 8) | 
                               packet[11];
        data.capacity = capacityRaw / 1000.0f;
      }
      break;
  }
}