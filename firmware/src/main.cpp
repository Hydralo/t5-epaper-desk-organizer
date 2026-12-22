// Desk organizer firmware: wake up, download a frame, show it, sleep.
//
// The board knows nothing about calendars or printers. The renderer sends a
// ready picture and says in the X-Sleep header how long to sleep.
//
// Button (GPIO21): a press refreshes now, holding it for 3 s opens Wi-Fi setup.

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <rom/miniz.h>

#include "board.h"
#include "settings.h"
#include "setup_portal.h"

static constexpr size_t MAX_BODY = 260 * 1024;      // a frame is about 15 KB
static constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
static constexpr uint32_t MIN_SLEEP_S = 30;
static constexpr uint32_t MAX_SLEEP_S = 12 * 3600;

// Survive deep sleep, but not a reset or a power cut.
RTC_DATA_ATTR static uint32_t failures = 0;
RTC_DATA_ATTR static bool lowBatteryShown = false;
RTC_DATA_ATTR static float volts = 0;               // battery, measured before the last sleep
RTC_DATA_ATTR static int32_t channel = 0;           // of the last network used,
RTC_DATA_ATTR static uint8_t bssid[6];              // to skip the Wi-Fi scan

static volatile uint8_t wifiReason = 0;             // why the router was not joined

// Says what the board itself sees of the network, not just that it failed.
static String wifiError(const Settings &s) {
    uint8_t reason = wifiReason;
    WiFi.disconnect();
    int found = WiFi.scanNetworks();
    int best = -1;
    for (int i = 0; i < found; i++) {
        if (WiFi.SSID(i) == s.ssid && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
    }
    String error;
    if (best < 0) {
        error = "No 2.4 GHz network " + s.ssid;
    } else if (reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
               reason == WIFI_REASON_HANDSHAKE_TIMEOUT) {
        error = "Wrong password for " + s.ssid + "?";
    } else {
        error = "Cannot join " + s.ssid;
    }
    // For a bug report: reason, signal, security (3 = WPA2, 4 = WPA/WPA2, 6 = WPA3, 7 = WPA2/WPA3).
    error += " (" + String(reason);
    if (best >= 0) error += ", " + String(WiFi.RSSI(best)) + " dBm, sec " + String(WiFi.encryptionType(best));
    WiFi.scanDelete();
    return error + ")";
}

static bool connectWifi(const Settings &s) {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // the strongest access point, not the first one
    wifiReason = 0;
    if (channel) WiFi.begin(s.ssid.c_str(), s.password.c_str(), channel, bssid);
    else WiFi.begin(s.ssid.c_str(), s.password.c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        uint32_t waited = millis() - start;
        if (waited > WIFI_TIMEOUT_MS) {
            channel = 0;
            return false;
        }
        if (channel && waited > 5000) {             // the router may have moved
            channel = 0;
            WiFi.disconnect();
            WiFi.begin(s.ssid.c_str(), s.password.c_str());
        }
        delay(20);
    }
    channel = WiFi.channel();
    memcpy(bssid, WiFi.BSSID(), sizeof(bssid));
    return true;
}

// zlib data to exactly FRAME_BYTES, using the decoder in the chip's ROM.
static bool inflate(const uint8_t *in, size_t inSize, uint8_t *out) {
    auto *decoder = static_cast<tinfl_decompressor *>(malloc(sizeof(tinfl_decompressor)));
    if (!decoder) return false;
    tinfl_init(decoder);
    size_t outSize = FRAME_BYTES;
    tinfl_status status = tinfl_decompress(decoder, in, &inSize, out, out, &outSize,
                                           TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(decoder);
    return status == TINFL_STATUS_DONE && outSize == FRAME_BYTES;
}

// Downloads a frame into `frame`. Returns an error to show, or "" if all is well.
static String download(const Settings &s, uint8_t *frame, uint32_t &sleepS) {
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    if (!http.begin(s.server + "/frame.bin")) return "Bad server address";
    const char *wanted[] = {"X-Sleep"};
    http.collectHeaders(wanted, 1);
    if (volts > 0) http.addHeader("Battery-Voltage", String(volts, 2));

    int code = http.GET();
    int size = http.getSize();
    String error;
    if (code < 0) {
        error = "Server does not answer";
    } else if (code != HTTP_CODE_OK) {
        error = "Server error " + String(code) + (code == 404 ? ": restart server.py" : "");
    } else if (size <= 0 || size > (int)MAX_BODY) {
        error = "Unexpected answer from server";
    } else {
        auto *body = static_cast<uint8_t *>(ps_malloc(size));
        if (!body) error = "Out of memory";
        else if (http.getStream().readBytes(body, size) != (size_t)size) error = "Download was cut off";
        else if (!inflate(body, size, frame)) error = "Damaged picture";
        free(body);
    }
    if (error.isEmpty()) {
        long asked = http.header("X-Sleep").toInt();
        if (asked > 0) sleepS = constrain((uint32_t)asked, MIN_SLEEP_S, MAX_SLEEP_S);
    }
    http.end();
    return error;
}

static String refresh(const Settings &s, uint32_t &sleepS) {
    uint8_t *frame = Board::frame();
    if (!frame) return "Out of memory";
    String error = connectWifi(s) ? download(s, frame, sleepS) : wifiError(s);
    // The radio is the biggest consumer: off before the slow screen update.
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (error.isEmpty()) {
        failures = 0;
        Board::show();
    } else {
        log_w("%s", error.c_str());
    }
    return error;
}

static void showError(const Settings &s, const String &error) {
    Board::message("No connection", error, "Server: " + s.server, "Hold the button for setup");
}

// On battery one lost connection is not worth a message, but the picture goes
// stale silently, so the second failure in a row is shown.
static uint32_t afterFailure(const Settings &s, const String &error) {
    failures++;
    if (failures == 1) return 2 * 60;
    if (failures == 2) showError(s, error);
    return failures < 8 ? 10 * 60 : 60 * 60;
}

static bool heldFor3s() {
    uint32_t start = millis();
    while (Board::buttonDown()) {
        if (millis() - start > 3000) return true;
        delay(20);
    }
    return false;
}

static void waitOrSetup(const Settings &s, uint32_t ms) {
    for (uint32_t start = millis(); millis() - start < ms; delay(20)) {
        if (Board::buttonDown() && heldFor3s()) {
            runSetupPortal(s);
            Board::sleep(MIN_SLEEP_S);              // then draw the frame again
        }
    }
}

// After power-on, RESET or setup somebody is watching: say what is going on,
// show errors at once and keep trying, so that fixing the server is enough.
static uint32_t firstRun(const Settings &s) {
    Board::message("Connecting", "Wi-Fi: " + s.ssid, "Server: " + s.server);
    String shown;
    for (uint32_t start = millis(); millis() - start < 5 * 60000;) {
        uint32_t sleepS = 10 * 60;
        String error = refresh(s, sleepS);
        if (error.isEmpty()) {
            // Keep the USB port up for a minute, so that new firmware can be
            // uploaded without the BOOT button.
            waitOrSetup(s, 60000);
            return sleepS > 60 + MIN_SLEEP_S ? sleepS - 60 : MIN_SLEEP_S;
        }
        // The signal level in brackets changes each time: no reason to redraw.
        String what = error.substring(0, error.indexOf(" ("));
        if (what != shown) showError(s, error);
        shown = what;
        waitOrSetup(s, 15000);
    }
    failures = 2;                                   // the error is on the screen already
    return 10 * 60;
}

// The battery pin shares its converter with the radio, so it is read only when
// Wi-Fi is done; the server gets the value on the next visit.
[[noreturn]] static void measureAndSleep(uint32_t seconds) {
    volts = Board::batteryVolts();
    Board::sleep(seconds);
}

void setup() {
    auto cause = esp_sleep_get_wakeup_cause();
    bool coldStart = cause == ESP_SLEEP_WAKEUP_UNDEFINED;
    Serial.begin(115200);
    Board::begin();
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        uint8_t reason = info.wifi_sta_disconnected.reason;
        if (reason != WIFI_REASON_ASSOC_LEAVE) wifiReason = reason;     // that one is us leaving
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    Settings settings = loadSettings();
    bool wantsSetup = !settings.complete() || (cause == ESP_SLEEP_WAKEUP_EXT1 && heldFor3s());

    log_i("wake %d, battery %.2f V", (int)cause, volts);
    if (Board::batteryEmpty(volts)) volts = Board::batteryVolts();      // it may be charged by now
    if (Board::batteryEmpty(volts)) {
        // Below this a LiPo cell wears out. Look again in an hour.
        if (!lowBatteryShown) Board::message("Battery is empty", "Connect a USB-C cable");
        lowBatteryShown = true;
        Board::sleep(3600);
    }
    lowBatteryShown = false;

    if (wantsSetup) {
        runSetupPortal(settings);                   // restarts once saved
        Board::message("Setup is off", "Press the button to open it again");
        Board::sleep(settings.complete() ? 60 : 0);
    }

    if (coldStart) measureAndSleep(firstRun(settings));

    uint32_t sleepS = 10 * 60;
    String error = refresh(settings, sleepS);
    measureAndSleep(error.isEmpty() ? sleepS : afterFailure(settings, error));
}

void loop() {}
