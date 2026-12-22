#include "board.h"

#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "epd_driver.h"
#include "firasans.h"

static constexpr gpio_num_t BUTTON = GPIO_NUM_21;
static constexpr int BATTERY_ADC = 14;              // behind a 1:2 divider

static uint8_t *buffer = nullptr;

void Board::begin() {
    rtc_gpio_deinit(BUTTON);
    pinMode(BUTTON, INPUT_PULLUP);
    epd_init();
}

uint8_t *Board::frame() {
    if (!buffer) {
        buffer = static_cast<uint8_t *>(ps_malloc(FRAME_BYTES));
        if (buffer) memset(buffer, 0xFF, FRAME_BYTES);
        else log_e("no PSRAM for the frame");
    }
    return buffer;
}

void Board::show() {
    if (!buffer) return;
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), buffer);
    epd_poweroff_all();
}

void Board::message(const String &title, const String &a, const String &b, const String &c) {
    if (!frame()) return;
    memset(buffer, 0xFF, FRAME_BYTES);
    int32_t y = 150;
    for (const String *line : {&title, &a, &b, &c}) {
        if (line->isEmpty()) continue;
        for (int from = 0, end; from <= (int)line->length(); from = end + 1) {
            end = line->indexOf('\n', from);
            if (end < 0) end = line->length();
            int32_t x = 60, baseline = y;
            writeln((GFXfont *)&FiraSans, line->substring(from, end).c_str(), &x, &baseline, buffer);
            y += 60;
        }
        if (line == &title) y += 30;
    }
    show();
}

bool Board::buttonDown() { return digitalRead(BUTTON) == LOW; }

float Board::batteryVolts() {
    // The divider is powered together with the screen. GPIO14 is on ADC2,
    // which Wi-Fi also uses: call this only while Wi-Fi is off.
    epd_poweron();
    delay(10);
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATTERY_ADC);
    epd_poweroff_all();
    float volts = mv / 8 * 2 / 1000.0f;
    return volts < 2.5f ? 0 : volts;
}

bool Board::batteryEmpty(float volts) { return volts > 0 && volts < 3.3f; }

void Board::sleep(uint32_t seconds) {
    log_i("sleep %u s", seconds);
    Serial.flush();
    while (buttonDown()) delay(20);                 // or it would wake at once
    epd_poweroff_all();
    if (seconds) esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
    esp_sleep_enable_ext1_wakeup(1ULL << BUTTON, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keeps the pull-up alive
    rtc_gpio_pullup_en(BUTTON);
    rtc_gpio_pulldown_dis(BUTTON);
    esp_deep_sleep_start();
}
