#pragma once
#include <Arduino.h>

#include "data/state.h"
#include "ui/screen.h"

// A page that changes a little at a time: only the first one makes the screen blink.
class ChangingPage {
protected:
    explicit ChangingPage(const Options &options);
    ~ChangingPage();
    void show();                            // the frame, as it has just been drawn

    State state;                            // empty but for the options

private:
    uint8_t *before;                        // what is on the screen
    bool first = true;
};

// Shows how far an update is, in steps of 10 percent: each one stops the
// download for about a second.
class Progress : ChangingPage {
public:
    Progress(const String &version, const Options &options);
    void show(int percent);

private:
    String version;
    uint32_t mood;
    int step = -1;
};

// Shows what the board does before there is a page to look at.
class StartPage : ChangingPage {
public:
    explicit StartPage(const Options &options) : ChangingPage(options) {}
    void show();

    Screen::Start start;
};
