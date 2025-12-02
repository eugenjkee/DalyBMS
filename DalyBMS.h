// DalyBMS.h
#ifndef DALY_BMS_H
#define DALY_BMS_H

#include <Arduino.h>
#include <NimBLEDevice.h>

struct BMSData {
  float voltage = 0;
  float current = 0;
  float soc = 0;
  float maxCellV = 0;
  float minCellV = 0;
  float temp = 0;
  float capacity = 0;
};

class DalyBMS {
public:
  DalyBMS(const char* name);
  void begin();
  void loop();
  bool isConnected() { return connected; }
  BMSData getData() { return data; }
  
  BMSData data;
  String bmsName;
  bool found = false;
  bool connected = false;
  
  NimBLEClient* client = nullptr;
  NimBLEAdvertisedDevice* device = nullptr;
  NimBLERemoteCharacteristic* txChar = nullptr;
  NimBLERemoteCharacteristic* rxChar = nullptr;
  
  void requestData();
  void parse(uint8_t* d, size_t len);
  void sendCmd(uint8_t cmd, uint8_t hash);

private:
  unsigned long lastReq = 0;
  bool tryConnect();
};

#endif