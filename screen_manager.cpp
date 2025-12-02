#include "screen_manager.h"
#include "ui.h"
#include "lvgl_v8_port.h"

void switchScreen() {
  lvgl_port_lock(-1);
  
  if (lv_scr_act() == ui_Screen1) {
    lv_scr_load(ui_Screen2);
  } else {
    lv_scr_load(ui_Screen1);
  }
  
  lvgl_port_unlock();
}