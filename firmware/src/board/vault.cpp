#include "board/vault.h"

#include <WiFi.h>
#include <esp_efuse.h>
#include <esp_hmac.h>
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>

#include "core/journal.h"

static constexpr uint8_t FORMAT = 1;
static constexpr size_t NONCE = 12, TAG = 16, HEAD = 1 + NONCE + TAG;
// The six slots of the chip can never be emptied. Whatever goes wrong, leave
// most of them to others.
static constexpr unsigned KEEP_FREE = 3;

// Any key for this purpose will do, whoever wrote it.
static esp_efuse_block_t findKey() {
    for (int i = EFUSE_BLK_KEY0; i < EFUSE_BLK_KEY_MAX; i++) {
        auto block = static_cast<esp_efuse_block_t>(i);
        if (esp_efuse_get_key_purpose(block) == ESP_EFUSE_KEY_PURPOSE_HMAC_UP && esp_efuse_get_key_dis_read(block)) return block;
    }
    return EFUSE_BLK_KEY_MAX;
}

static bool writeKey() {
    RTC_DATA_ATTR static bool tried = false;
    if (tried) return false;
    tried = true;
    if (esp_efuse_count_unused_key_blocks() <= KEEP_FREE) {
        Journal::write(NO_KEY);
        return false;
    }
    uint8_t key[32];
    // The noise of the radio is what makes the numbers random.
    const bool radio = WiFi.getMode() != WIFI_OFF;
    WiFi.persistent(false);
    if (!radio && !WiFi.mode(WIFI_STA)) {
        Journal::write(NO_KEY, 0, -1);
        return false;
    }
    delay(100);
    esp_fill_random(key, sizeof(key));
    if (!radio) WiFi.mode(WIFI_OFF);
    esp_err_t error = esp_efuse_write_key(esp_efuse_find_unused_key_block(), ESP_EFUSE_KEY_PURPOSE_HMAC_UP, key, sizeof(key));
    mbedtls_platform_zeroize(key, sizeof(key));
    if (error) Journal::write(NO_KEY, 0, error);
    else Journal::write(KEY_WRITTEN, esp_efuse_count_unused_key_blocks());
    return !error;
}

bool Vault::hasKey() { return findKey() != EFUSE_BLK_KEY_MAX; }
bool Vault::ready() { return hasKey() || (writeKey() && hasKey()); }

// Another one for each purpose, so that others can use the one in the chip too.
static bool derive(const char *purpose, uint8_t (&key)[32]) {
    const esp_efuse_block_t block = findKey();
    return block != EFUSE_BLK_KEY_MAX && !esp_hmac_calculate(static_cast<hmac_key_id_t>(block - EFUSE_BLK_KEY0), purpose, strlen(purpose), key);
}

String Vault::badge() {
    uint8_t code[32];
    if (!derive("t5-epaper-desk-organizer computer 1", code)) return "";
    char text[65];
    for (int i = 0; i < 32; i++) snprintf(text + i * 2, 3, "%02x", code[i]);
    return text;
}

template <typename Work>
static bool withKey(Work work) {
    uint8_t key[32];
    if (!derive("t5-epaper-desk-organizer settings 1", key)) return false;
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    bool ok = !mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256) && work(gcm, key);
    mbedtls_gcm_free(&gcm);
    mbedtls_platform_zeroize(key, sizeof(key));
    return ok;
}

// format | nonce | tag | text
std::vector<uint8_t> Vault::seal(const String &text) {
    std::vector<uint8_t> out(HEAD + text.length());
    if (!ready()) return {};
    out[0] = FORMAT;
    bool ok = withKey([&](mbedtls_gcm_context &gcm, const uint8_t *key) {
        // A nonce must never come twice for different texts. With the radio off the
        // random numbers may be poor, so the text itself takes part in it.
        uint8_t salted[32], hash[32];
        esp_fill_random(salted, sizeof(salted));
        std::vector<uint8_t> all(salted, salted + sizeof(salted));
        all.insert(all.end(), text.c_str(), text.c_str() + text.length());
        bool hashed = !mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, 32, all.data(), all.size(), hash);
        mbedtls_platform_zeroize(all.data(), all.size());
        memcpy(&out[1], hash, NONCE);
        return hashed && !mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, text.length(), &out[1], NONCE, &out[0], 1,
                                          reinterpret_cast<const uint8_t *>(text.c_str()), &out[HEAD], TAG, &out[1 + NONCE]);
    });
    if (!ok || open(out) != text) return {};
    return out;
}

String Vault::open(const std::vector<uint8_t> &sealed) {
    if (sealed.size() <= HEAD || sealed[0] != FORMAT) return "";
    std::vector<uint8_t> text(sealed.size() - HEAD);
    bool ok = withKey([&](mbedtls_gcm_context &gcm, const uint8_t *) {
        return !mbedtls_gcm_auth_decrypt(&gcm, text.size(), &sealed[1], NONCE, &sealed[0], 1, &sealed[1 + NONCE], TAG,
                                         &sealed[HEAD], text.data());
    });
    String out;
    if (ok) out.concat(reinterpret_cast<const char *>(text.data()), text.size());
    mbedtls_platform_zeroize(text.data(), text.size());
    return out;
}
