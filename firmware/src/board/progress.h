#pragma once
#include <Arduino.h>

#include "data/state.h"

// Shows how far an update is, in steps of 10 percent: each one stops the
// download for about a second.
class Progress {
public:
    Progress(const String &version, const Options &options);
    ~Progress();
    void show(int percent);

private:
    String version;
    State state;                            // empty but for the options
    uint32_t mood;
    int step = -1;
    uint8_t *before;                        // what is on the screen
};
