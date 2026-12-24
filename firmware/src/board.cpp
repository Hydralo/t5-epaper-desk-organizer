#include "board.h"

#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <sys/time.h>

#include "epd_driver.h"
#include "firasans.h"

static constexpr gpio_num_t BUTTON = GPIO_NUM_21;
static constexpr int BATTERY_ADC = 14;              // behind a 1:2 divider

static constexpr int CLOCK_ADDRESS = 0x51, SDA_PIN = 18, SCL_PIN = 17;      // PCF8563

static uint8_t *buffer = nullptr;
bool Board::rotated = false;

// By 180 degrees: the pixels in reverse order.
static void turn(uint8_t *image, size_t size) {
    for (size_t i = 0, j = size - 1; i < j; i++, j--) std::swap(image[i], image[j]);
    for (size_t i = 0; i < size; i++) image[i] = image[i] << 4 | image[i] >> 4;
}

void Board::begin() {
    rtc_gpio_deinit(BUTTON);
    pinMode(BUTTON, INPUT_PULLUP);
    Wire.begin(SDA_PIN, SCL_PIN);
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
    if (rotated) turn(buffer, FRAME_BYTES);
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), buffer);
    epd_poweroff_all();
}

void Board::patch(uint8_t *image, int x, int y, int w, int h, bool white) {
    if (rotated) {
        turn(image, w / 2 * h);
        x = W - x - w;
        y = H - y - h;
    }
    epd_poweron();
    epd_draw_image({.x = x, .y = y, .width = w, .height = h}, image, white ? WHITE_ON_WHITE : BLACK_ON_WHITE);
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

static uint8_t toBcd(int v) { return v / 10 << 4 | v % 10; }
static int fromBcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

bool Board::setClock(uint32_t utc) {
    timeval tv{(time_t)utc, 0};
    settimeofday(&tv, nullptr);                     // a spare, less exact while asleep
    Minutes m = utc / 60;
    Date d = dateOf(m);
    const uint8_t registers[] = {0, 0, toBcd(utc % 60), toBcd(m % 60), toBcd(m % DAY / 60),
                                 toBcd(d.day), (uint8_t)((d.weekday + 1) % 7), toBcd(d.month), toBcd(d.year % 100)};
    Wire.beginTransmission(CLOCK_ADDRESS);
    Wire.write((uint8_t)0);
    Wire.write(registers, sizeof(registers));
    return Wire.endTransmission() == 0;
}

uint32_t Board::clock() {
    uint8_t r[7];
    Wire.beginTransmission(CLOCK_ADDRESS);
    Wire.write((uint8_t)2);
    bool ok = Wire.endTransmission() == 0 && Wire.requestFrom(CLOCK_ADDRESS, 7) == 7;
    for (uint8_t &v : r) v = ok ? Wire.read() : 0;
    if (ok && !(r[0] & 0x80)) {                     // the top bit: it has lost power
        char iso[24];
        snprintf(iso, sizeof(iso), "20%02d-%02d-%02dT%02d:%02d", fromBcd(r[6]), fromBcd(r[5] & 0x1F),
                 fromBcd(r[3] & 0x3F), fromBcd(r[2] & 0x3F), fromBcd(r[1] & 0x7F));
        Minutes m = parseTime(iso);
        if (m != NEVER) return m * 60u + fromBcd(r[0] & 0x7F);
    }
    log_w("no time from the clock chip");
    time_t spare = time(nullptr);
    return spare > 1700000000 ? spare : 0;
}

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

// Rough LiPo curve, good enough for a "charge me" hint.
int Board::batteryPercent(float volts) {
    static const float CURVE[][2] = {{3.3f, 0}, {3.6f, 10}, {3.7f, 25}, {3.8f, 50}, {3.95f, 75}, {4.2f, 100}};
    if (volts <= 0) return -1;
    if (volts <= CURVE[0][0]) return 0;
    for (int i = 1; i < 6; i++) {
        const float *a = CURVE[i - 1], *b = CURVE[i];
        if (volts <= b[0]) return lroundf(a[1] + (b[1] - a[1]) * (volts - a[0]) / (b[0] - a[0]));
    }
    return 100;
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
