#pragma once
#include <string>

constexpr char VERSION[] = "0.13.1";                // a release has the tag v0.13.1
constexpr char REPOSITORY[] = "Hydralo/t5-epaper-desk-organizer";

// "1.2.3" as one number and back. 0: not such a version, for example one from a file.
int versionCode(const std::string &version);
std::string versionText(int code);

// Is version `a` later than `b`? Both like "1.2.3", with or without a "v".
bool newer(const std::string &a, const std::string &b);

// The version of the latest release with a firmware.bin, from the list of
// releases on GitHub. Empty if there is none, or if it is not such a list.
std::string latestRelease(const char *json);
