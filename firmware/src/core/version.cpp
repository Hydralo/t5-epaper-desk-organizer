#include "core/version.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

static bool parse(const std::string &text, int (&out)[3]) {
    int used = 0;
    const char *s = text.c_str() + (text[0] == 'v');
    return sscanf(s, "%4d.%4d.%4d%n", &out[0], &out[1], &out[2], &used) == 3 && !s[used];
}

int versionCode(const std::string &version) {
    int part[3];
    return parse(version, part) ? part[0] * 10000 + part[1] * 100 + part[2] : 0;
}

std::string versionText(int code) {
    char text[40];
    snprintf(text, sizeof(text), "%d.%d.%d", code / 10000, code / 100 % 100, code % 100);
    return text;
}

bool newer(const std::string &a, const std::string &b) {
    int x[3], y[3];
    if (!parse(a, x) || !parse(b, y)) return false;
    for (int i = 0; i < 3; i++) {
        if (x[i] != y[i]) return x[i] > y[i];
    }
    return false;
}

std::string latestRelease(const char *json) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return "";
    std::string best;
    for (JsonVariantConst release : doc.as<JsonArrayConst>()) {
        const char *tag = release["tag_name"];
        if (!tag || release["draft"] == true) continue;
        for (JsonVariantConst asset : release["assets"].as<JsonArrayConst>()) {
            // The tag goes into an address, so nothing but a plain version will do.
            if (asset["name"] == "firmware.bin" && newer(tag, best.empty() ? "0.0.0" : best)) best = tag + (tag[0] == 'v');
        }
    }
    return best;
}
