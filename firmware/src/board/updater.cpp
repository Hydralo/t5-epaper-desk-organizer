#include "board/updater.h"

#include <HTTPClient.h>
#include <Preferences.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_app_format.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

#include "board/guard.h"
#include "board/link.h"
#include "core/download.h"
#include "core/journal.h"

static constexpr uint64_t TRIAL_US = 10 * 60 * 1000000ULL;

// Tells the Arduino core not to approve a new version by itself. Without "C" it
// would silently do so, and nothing would ever be rolled back.
extern "C" bool verifyRollbackLater() { return true; }

static String load(const char *key) {
    Preferences p;
    String value;
    if (p.begin("update", true)) {
        value = p.getString(key);
        p.end();
    }
    return value;
}

static void store(const char *key, const String &value) {
    Preferences p;
    p.begin("update", false);
    if (value.isEmpty()) p.remove(key);
    else p.putString(key, value);
    p.end();
}

static String take(const char *key) {
    String value = load(key);
    if (!value.isEmpty()) store(key, "");
    return value;
}

namespace Updater {

String write(uint8_t *data, size_t size, bool first) {
    if (first) {
        // The files for a cable also hold a boot loader, and would be accepted without this check.
        const size_t at = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
        uint32_t magic = 0;
        if (size >= at + sizeof(magic)) memcpy(&magic, data + at, sizeof(magic));
        if (magic != ESP_APP_DESC_MAGIC_WORD) return "This is not an update for the board: choose firmware.bin";
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) return Update.errorString();
    }
    return Update.write(data, size) == size ? "" : Update.errorString();
}

String finish() {
    if (!Update.end(true)) return Update.errorString();
    // Until it has proved itself. A version from a file has no number yet.
    if (load("trying").isEmpty()) store("trying", "The new version");
    return "";
}

void abandon() { Update.abort(); }

String install(const String &version, const std::function<void(int)> &progress) {
    WiFiClientSecure tls;
    tls.setCACertBundle(CERTIFICATES);
    tls.setHandshakeTimeout(15);
    HTTPClient http;
    http.setConnectTimeout(10000);
    http.setTimeout(15000);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);     // GitHub keeps the files elsewhere
    const String url = String("https://github.com/") + REPOSITORY + "/releases/download/v" + version + "/firmware.bin";

    FileServer server;
    server.now = [] { return (uint32_t)millis(); };
    server.wait = [](uint32_t ms) {
        Guard::feed();
        delay(ms);
    };
    server.open = [&](int from, int &size, int &code) {
        http.end();
        tls.stop();
        Guard::feed();
        // The core joins the Wi-Fi again by itself.
        for (uint32_t start = millis(); WiFi.status() != WL_CONNECTED && millis() - start < 15000;) delay(50);
        http.begin(tls, url);
        if (from) http.addHeader("Range", "bytes=" + String(from) + "-");
        code = linkFault(http.GET(), tls);
        size = http.getSize();
        return code == (from ? HTTP_CODE_PARTIAL_CONTENT : HTTP_CODE_OK) && size > 0;
    };
    // Not readBytes(): it gives up after a second of silence, whatever setTimeout() says.
    // Stream has a time limit of its own, and WiFiClientSecure does not pass it on.
    server.read = [&](uint8_t *to, int size) {
        const int got = tls.read(to, size);
        if (got > 0) return got;
        return tls.connected() ? 0 : -1;
    };
    server.broke = [](int percent, int why) { Journal::write(DOWNLOAD_BROKE, WiFi.RSSI(), percent + why * 256); };

    WiFi.setSleep(false);
    Download download;
    String error = download.run(server, [&](uint8_t *data, int size) -> std::string {
        Guard::feed();
        String problem = write(data, size, download.done == 0);
        if (problem.isEmpty()) progress(int64_t(download.done + size) * 100 / download.size);
        return problem.c_str();
    }).c_str();
    http.end();
    if (error.isEmpty()) {
        store("trying", version);
        error = finish();
    }
    if (!error.isEmpty()) {
        abandon();
        store("trying", "");
    }
    return error;
}

bool onTrial() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
}

void begin() {
    if (onTrial()) {
        // If it hangs, a restart brings the old version back.
        const esp_timer_create_args_t args = {[](void *) { if (onTrial()) esp_restart(); }, nullptr, ESP_TIMER_TASK, "trial", false};
        esp_timer_handle_t timer;
        ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
        ESP_ERROR_CHECK(esp_timer_start_once(timer, TRIAL_US));
    } else if (esp_reset_reason() != ESP_RST_DEEPSLEEP) {
        String tried = take("trying");                          // confirm() would have removed it
        if (!tried.isEmpty()) {
            store("undone", tried);
            const String why = take("why");
            Journal::write(WENT_BACK, why.isEmpty() ? (int)DIED : why.toInt(), versionCode(tried.c_str()));
        }
    }
}

void confirm() {
    if (!onTrial()) return;
    store("trying", "");
    store("why", "");
    esp_ota_mark_app_valid_cancel_rollback();
    Journal::write(INSTALLED, 0, versionCode(VERSION));
}

void undo(Undone why) {
    store("why", String(why));
    esp_ota_mark_app_invalid_rollback_and_reboot();
    esp_restart();                                              // there was nothing to go back to
}

void noteLatest(const String &version) {
    if (version != load("latest")) store("latest", version);
}

String available() {
    String latest = load("latest");
    return newer(latest.c_str(), VERSION) ? latest : "";
}

bool worthNews() {
    String version = available();
    return !version.isEmpty() && version != load("seen");
}

void newsSeen() { store("seen", load("latest")); }
void request() { store("request", available()); }
String takeRequest() { return take("request"); }
String takeUndone() { return take("undone"); }

}
