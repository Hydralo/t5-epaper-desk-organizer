#pragma once
#include <Arduino.h>

#include <functional>

#include "core/journal.h"

#include "core/version.h"

// New firmware goes into the half of the flash that is not running. After the
// restart it is on trial: unless it calls confirm(), the next restart brings
// the old one back. That is done by the boot loader, so it works even if the new
// version crashes at once.
namespace Updater {

// Receives firmware.bin piece by piece. All return an error to show, or "".
String write(uint8_t *data, size_t size, bool first);
String finish();                    // checks the whole file, then the next restart uses it
void abandon();

// From GitHub, needs Wi-Fi. Calls Guard::feed() too. Calls `progress` with the percentage.
String install(const String &version, const std::function<void(int)> &progress);

void begin();                       // call at every start
bool onTrial();
void confirm();                     // this version works
[[noreturn]] void undo(Undone why);           // it does not: back to the old one

// Which versions there are. All of this survives a power cut.
void noteLatest(const String &version);     // the latest on GitHub
String available();                 // newer than this one, or ""
bool worthNews();                   // the owner has not been told about it yet
void newsSeen();
void request();                     // install it after the restart
String takeRequest();               // once: a failed attempt must not repeat for ever
String takeUndone();                // the version that was brought back from, once
}

// The certificates of all public authorities, part of the libraries of the chip.
extern const uint8_t CERTIFICATES[] asm("_binary_x509_crt_bundle_start");
