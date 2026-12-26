// Display, touch and backlight of the Guition ESP32-4848S040 (ST7701 + GT911).
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Bus_RGB bus_;
  lgfx::Panel_ST7701_guition_esp32_4848S040 panel_;
  lgfx::Touch_GT911 touch_;
  lgfx::Light_PWM light_;

 public:
  LGFX() {
    auto p = panel_.config();
    p.memory_width = p.panel_width = 480;
    p.memory_height = p.panel_height = 480;
    panel_.config(p);

    auto d = panel_.config_detail();
    d.pin_cs = 39;
    d.pin_sclk = 48;
    d.pin_mosi = 47;
    panel_.config_detail(d);

    auto b = bus_.config();
    b.panel = &panel_;
    b.pin_d0 = 4;    // B0
    b.pin_d1 = 5;
    b.pin_d2 = 6;
    b.pin_d3 = 7;
    b.pin_d4 = 15;   // B4
    b.pin_d5 = 8;    // G0
    b.pin_d6 = 20;
    b.pin_d7 = 3;
    b.pin_d8 = 46;
    b.pin_d9 = 9;
    b.pin_d10 = 10;  // G5
    b.pin_d11 = 11;  // R0
    b.pin_d12 = 12;
    b.pin_d13 = 13;
    b.pin_d14 = 14;
    b.pin_d15 = 0;   // R4 (also the BOOT button, so BOOT is not usable here)
    b.pin_henable = 18;
    b.pin_vsync = 17;
    b.pin_hsync = 16;
    b.pin_pclk = 21;
    b.freq_write = 12000000;
    b.hsync_polarity = 0;
    b.hsync_front_porch = 10;
    b.hsync_pulse_width = 8;
    b.hsync_back_porch = 50;
    b.vsync_polarity = 0;
    b.vsync_front_porch = 10;
    b.vsync_pulse_width = 8;
    b.vsync_back_porch = 20;
    b.pclk_idle_high = 0;
    b.de_idle_high = 1;
    bus_.config(b);
    panel_.setBus(&bus_);

    auto t = touch_.config();
    t.x_min = 0;
    t.x_max = 479;
    t.y_min = 0;
    t.y_max = 479;
    t.bus_shared = false;
    t.i2c_port = 1;
    t.pin_sda = 19;
    t.pin_scl = 45;
    t.pin_int = -1;
    t.pin_rst = -1;
    t.freq = 400000;
    touch_.config(t);
    panel_.setTouch(&touch_);

    auto l = light_.config();
    l.pin_bl = 38;
    light_.config(l);
    panel_.setLight(&light_);

    setPanel(&panel_);
  }
};
