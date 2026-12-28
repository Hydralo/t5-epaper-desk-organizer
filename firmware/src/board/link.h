#pragma once
#include <WiFiClientSecure.h>

#include "core/journal.h"

// HTTPClient calls everything -1 that goes wrong before the request. This finds
// out what it was: the name, the connection or the encryption.
inline int linkFault(int code, WiFiClientSecure &tls) {
    if (code != -1) return code;
    char text[2];
    const int error = tls.lastError(text, sizeof(text));
    return error ? error : NO_NAME;
}
