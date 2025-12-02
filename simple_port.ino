#include <Arduino.h>
#include <ESP_Knob.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include "lvgl_v8_port.h"
#include "ui.h"
#include "DalyBMS.h"
#include "ui_helpers.h"
#include "screen_manager.h"

#define GPIO_NUM_KNOB_PIN_A     6
#define GPIO_NUM_KNOB_PIN_B     5

using namespace esp_panel::drivers;
using namespace esp_panel::board;

ESP_Knob *knob;
DalyBMS bms("DL-Power BOX");

void onKnobLeftEventCallback(int count, void *usr_data) {
    switchScreen();
}

void onKnobRightEventCallback(int count, void *usr_data) {
    switchScreen();
}

void ui_task(void* pv) {
    (void)pv;
    char buf[128];
    
    for (;;) {
        BMSData data = bms.getData();
        
        lvgl_port_lock(-1);
        ui_update_screen(data.soc, data.capacity, data.voltage, data.current);
        lvgl_port_unlock();

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void setup()
{
    Serial.begin(115200);
    delay(1000);

    Board *board = new Board();
    board->init();

#if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();

    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();

    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
#endif
#endif
    assert(board->begin());

    lvgl_port_init(board->getLCD(), board->getTouch());
    
    /*knob initialization*/
    knob = new ESP_Knob(GPIO_NUM_KNOB_PIN_A, GPIO_NUM_KNOB_PIN_B);
    knob->begin();
    knob->attachLeftEventCallback(onKnobLeftEventCallback);
    knob->attachRightEventCallback(onKnobRightEventCallback);

    lvgl_port_lock(-1);
    ui_init();
    lvgl_port_unlock();
    
    bms.begin();
    
    xTaskCreate(ui_task, "ui_task", 8192, NULL, 1, NULL);
}

void loop()
{
    bms.loop();
    lv_timer_handler();
    delay(5);
}