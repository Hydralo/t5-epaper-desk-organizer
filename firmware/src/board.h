#pragma once
#include <Arduino.h>

static constexpr int SCREEN_W = 960, SCREEN_H = 540;
static constexpr size_t FRAME_BYTES = SCREEN_W / 2 * SCREEN_H;  // two pixels per byte, the left one in the low half

// Everything specific to the LilyGO T5 4.7" S3 V2.3.
namespace Board {
void begin();
uint8_t *frame();                   // buffer that show() puts on the screen, or null
void show();
void message(const String &title, const String &a = "", const String &b = "", const String &c = "");
bool buttonDown();
float batteryVolts();               // 0 if there seems to be no battery
bool batteryEmpty(float volts);
[[noreturn]] void sleep(uint32_t seconds);  // 0: until the button is pressed
}
