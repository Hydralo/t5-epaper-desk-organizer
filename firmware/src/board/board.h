#pragma once
#include <Arduino.h>

#include "ui/screen.h"

// The one on the board does everything. Three more can be connected for a case.
enum Button { NO_BUTTON, BOARD_BUTTON, PREVIOUS_BUTTON, SELECT_BUTTON, NEXT_BUTTON };

// Everything specific to the LilyGO T5 4.7" S3 V2.3.
namespace Board {
void begin();
void usbPort(bool on);              // off: the computer does not see the board at all
extern bool rotated;                // turn everything by 180 degrees
extern bool dark;                   // white on black, the frame stays black on white
uint8_t *frame();                   // buffer that show() puts on the screen, or null
void show();                        // changes the frame if rotated or dark
// Turns the black dots of a small image black or white, without a flash. The
// image is changed if rotated; x and w must be even.
void patch(uint8_t *image, int x, int y, int w, int h, bool white);
void showPart(const Area &area);     // only this part of the frame, the rest of the screen stays
void showChange(const uint8_t *before);     // where the frame differs from this one, without a flash
void rest();                        // power off for the screen; whatever needs it turns it on
void message(Icon icon, const String &title, const String &text);    // the whole screen, lines end with \n
bool buttonDown();                  // the one on the board
Button pressed();                   // since forgetPress(), also while the board was busy
Button wokenBy();                   // the press that ended the sleep
void forgetPress();
void setClock(uint32_t utc);        // of the processor
bool saveClock();                   // to the chip that keeps better time; false if it does not answer
uint32_t clock();                   // seconds since 1970, UTC; 0 if not set. Quick
float batteryVolts();               // 0 if there seems to be no battery
int batteryPercent(float volts);    // -1 on a cable
bool batteryEmpty(float volts);
[[noreturn]] void sleep(uint32_t seconds);  // 0: until the button is pressed
}
