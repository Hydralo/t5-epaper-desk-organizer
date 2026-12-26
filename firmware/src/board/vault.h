#pragma once
#include <Arduino.h>

#include <vector>

// Encrypts what must not be readable in a copy of the flash. The key is made
// from one inside the chip that no program can read, only use. If the chip has
// none of the right kind, one is written, once and for ever.
//
// This does not stop somebody who puts firmware of their own on the board: it can
// ask the chip just as this one does.
namespace Vault {
bool hasKey();
bool ready();                                       // writes the key if there is none. False: that failed
std::vector<uint8_t> seal(const String &text);      // empty if it failed
String badge();                                     // tells this board from others, for ever. Empty without a key. Says nothing about the key
String open(const std::vector<uint8_t> &sealed);    // empty if it is damaged or from another board
}
