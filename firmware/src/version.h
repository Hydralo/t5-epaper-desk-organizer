#pragma once
#include <string>

constexpr char VERSION[] = "0.1.1";                 // a release has the tag v0.1.1
constexpr char REPOSITORY[] = "Hydralo/t5-epaper-desk-organizer";

// Is version `a` later than `b`? Both like "1.2.3", with or without a "v".
bool newer(const std::string &a, const std::string &b);

// The version of the latest release with a firmware.bin, from the list of
// releases on GitHub. Empty if there is none, or if it is not such a list.
std::string latestRelease(const char *json);
