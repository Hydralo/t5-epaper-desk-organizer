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
RTC_DATA_ATTR static int32_t channel = 0;           // of the last network used,
RTC_DATA_ATTR static uint8_t bssid[6];              // to skip the Wi-Fi scan

static bool connectWifi(const Settings &s) {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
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
static String download(const Settings &s, float volts, uint8_t *frame, uint32_t &sleepS) {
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
        error = "Server error " + String(code);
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

// The picture on the screen goes stale silently, so say so on the second
// failure in a row. One lost connection is not worth a message.
static uint32_t afterFailure(const String &error, const Settings &s) {
    failures++;
    log_w("failure %u: %s", failures, error.c_str());
    if (failures == 1) return 2 * 60;
    if (failures == 2) {
        Board::message("No connection", error, s.server, "Hold the button for 3 s to change settings");
    }
    return failures < 8 ? 10 * 60 : 60 * 60;
}

static uint32_t refresh(const Settings &s, float volts) {
    uint32_t sleepS = 10 * 60;
    uint8_t *frame = Board::frame();
    if (!frame) return sleepS;

    String error = connectWifi(s) ? download(s, volts, frame, sleepS) : String("Cannot join Wi-Fi ") + s.ssid;
    // The radio is the biggest consumer: off before the slow screen update.
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    if (!error.isEmpty()) return afterFailure(error, s);

    failures = 0;
    Board::show();
    return sleepS;
}

static bool heldFor3s() {
    uint32_t start = millis();
    while (Board::buttonDown()) {
        if (millis() - start > 3000) return true;
        delay(20);
    }
    return false;
}

void setup() {
    auto cause = esp_sleep_get_wakeup_cause();
    bool coldStart = cause == ESP_SLEEP_WAKEUP_UNDEFINED;
    Serial.begin(115200);
    Board::begin();

    Settings settings = loadSettings();
    bool wantsSetup = !settings.complete() || (cause == ESP_SLEEP_WAKEUP_EXT1 && heldFor3s());

    float volts = Board::batteryVolts();
    log_i("wake %d, battery %.2f V", (int)cause, volts);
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

    uint32_t sleepS = refresh(settings, volts);

    // After RESET keep the USB port up for a minute, so that new firmware can
    // be uploaded without the BOOT button.
    if (coldStart) {
        for (uint32_t start = millis(); millis() - start < 60000;) {
            if (Board::buttonDown() && heldFor3s()) {
                runSetupPortal(settings);
                Board::sleep(MIN_SLEEP_S);          // then draw the frame again
            }
            delay(20);
        }
        sleepS = sleepS > 60 + MIN_SLEEP_S ? sleepS - 60 : MIN_SLEEP_S;
    }
    Board::sleep(sleepS);
}

void loop() {}
