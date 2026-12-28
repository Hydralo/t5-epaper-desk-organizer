#include "board/board.h"

#include "board/guard.h"
#include "core/journal.h"

#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_ipc_isr.h>
#include <esp_rom_sys.h>
#include <esp_sleep.h>
#include <soc/gpio_reg.h>
#include <soc/rtc_cntl_reg.h>
#include <sys/time.h>

#include "epd_driver.h"

static constexpr gpio_num_t BUTTON = GPIO_NUM_21;
// Of the case, to GND: on the 4-pin connector P5 and on the pin header. The slot
// for a memory card shares two of them, so it has to stay empty.
static DRAM_ATTR const gpio_num_t CASE_PINS[] = {GPIO_NUM_15, GPIO_NUM_10, GPIO_NUM_16};
static DRAM_ATTR const Button CASE_BUTTONS[] = {PREVIOUS_BUTTON, SELECT_BUTTON, NEXT_BUTTON};
static constexpr int CASE_COUNT = 3;
RTC_DATA_ATTR static bool stuck[CASE_COUNT];        // always low, so something else is connected
RTC_DATA_ATTR static bool jammed = false;           // the button of the board stays down
static constexpr int BATTERY_ADC = 14;              // behind a 1:2 divider

static constexpr gpio_num_t SHIFT_DATA = GPIO_NUM_13, SHIFT_CLOCK = GPIO_NUM_12, SHIFT_STROBE = GPIO_NUM_0;
static constexpr int CLOCK_ADDRESS = 0x51, SDA_PIN = 18, SCL_PIN = 17;      // PCF8563

static uint8_t *buffer = nullptr;
bool Board::rotated = false;
bool Board::dark = false;
static volatile Button pressSeen = NO_BUTTON;

static void IRAM_ATTR onPress() { pressSeen = BOARD_BUTTON; }

static bool IRAM_ATTR isLow(gpio_num_t pin) { return !(REG_READ(GPIO_IN_REG) >> pin & 1); }

// Contacts bounce, also when they open. A press counts only if the pin had been
// quiet before, and not if it is just a spike picked up by the wires.
static void IRAM_ATTR onCaseEdge(void *arg) {
    static DRAM_ATTR volatile uint32_t edgeAt[CASE_COUNT];
    const int i = (int)arg;
    const uint32_t now = millis();
    const bool quiet = now - edgeAt[i] > 30;
    edgeAt[i] = now;
    if (!quiet || !isLow(CASE_PINS[i])) return;
    esp_rom_delay_us(200);
    if (isLow(CASE_PINS[i])) pressSeen = CASE_BUTTONS[i];
}

static bool powered = false;                        // the screen and the pull-ups of the clock's bus

// Connects the supply of the screen. Its empty capacitors (22 uF) take their
// charge from those of the processor (54 uF), so 3.3 V must fall to about 2.4 V
// until the regulator catches up. That is the limit of the brownout detector, which
// restarts the board every now and then. The dip is harmless as long as nobody
// reads the flash meanwhile: hence IRAM, no interrupts and the other core stopped.
static void IRAM_ATTR connectScreen() {
    static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&lock);
    esp_ipc_isr_stall_other_cpu();
    CLEAR_PERI_REG_MASK(RTC_CNTL_BROWN_OUT_REG, RTC_CNTL_BROWN_OUT_ENA);
    // Only the supply and STV; the other bits epd_init() sends are not wired on this board.
    REG_WRITE(GPIO_OUT_W1TC_REG, BIT(SHIFT_STROBE));
    for (int bit = 7; bit >= 0; bit--) {
        REG_WRITE(GPIO_OUT_W1TC_REG, BIT(SHIFT_CLOCK));
        REG_WRITE(bit == 5 || bit == 4 ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, BIT(SHIFT_DATA));
        REG_WRITE(GPIO_OUT_W1TS_REG, BIT(SHIFT_CLOCK));
    }
    REG_WRITE(GPIO_OUT_W1TS_REG, BIT(SHIFT_STROBE));
    esp_rom_delay_us(2000);
    SET_PERI_REG_MASK(RTC_CNTL_BROWN_OUT_REG, RTC_CNTL_BROWN_OUT_ENA);
    esp_ipc_isr_release_other_cpu();
    portEXIT_CRITICAL(&lock);
}

static void powerOn() {
    if (powered) return;
    connectScreen();
    epd_poweron();
    powered = true;
}

void Board::rest() {
    epd_poweroff_all();
    powered = false;
}

// By 180 degrees: the pixels in reverse order.
static void turn(uint8_t *image, size_t size) {
    for (size_t i = 0, j = size - 1; i < j; i++, j--) std::swap(image[i], image[j]);
    for (size_t i = 0; i < size; i++) image[i] = image[i] << 4 | image[i] >> 4;
}

static void invert(uint8_t *image, size_t size) {
    for (size_t i = 0; i < size; i++) image[i] = ~image[i];
}

// Off: the pins go to the other USB controller of the chip, which is not in use.
void Board::usbPort(bool on) {
    constexpr uint32_t OTHER = RTC_CNTL_SW_HW_USB_PHY_SEL | RTC_CNTL_SW_USB_PHY_SEL;
    if (on) CLEAR_PERI_REG_MASK(RTC_CNTL_USB_CONF_REG, OTHER);
    else SET_PERI_REG_MASK(RTC_CNTL_USB_CONF_REG, OTHER);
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
    if (dark) invert(buffer, FRAME_BYTES);
    const Step before = Guard::doing(DRAWING);
    powerOn();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), buffer);
    Board::rest();
    Guard::doing(before);
}

void Board::showPart(const Area &a) {
    if (!buffer) return;
    auto *image = static_cast<uint8_t *>(ps_malloc(a.w / 2 * a.h));
    if (!image) return;
    for (int y = 0; y < a.h; y++) memcpy(image + y * a.w / 2, buffer + ((a.y + y) * W + a.x) / 2, a.w / 2);
    Rect_t area = {.x = a.x, .y = a.y, .width = a.w, .height = a.h};
    if (rotated) {
        turn(image, a.w / 2 * a.h);
        area.x = W - a.x - a.w;
        area.y = H - a.y - a.h;
    }
    if (dark) invert(image, a.w / 2 * a.h);
    const Step before = Guard::doing(DRAWING);
    powerOn();
    epd_clear_area(area);
    epd_draw_image(area, image, BLACK_ON_WHITE);
    Board::rest();
    Guard::doing(before);
    free(image);
}

void Board::patch(uint8_t *image, int x, int y, int w, int h, bool white) {
    if (rotated) {
        turn(image, w / 2 * h);
        x = W - x - w;
        y = H - y - h;
    }
    powerOn();
    epd_draw_image({.x = x, .y = y, .width = w, .height = h}, image, white != dark ? WHITE_ON_WHITE : BLACK_ON_WHITE);
}

// Two passes over the rows that changed: what gets lighter becomes white, then
// everything that changed gets its new gray.
void Board::showChange(const uint8_t *before) {
    constexpr int ROW = W / 2;
    if (!buffer) return;
    int top = 0, bottom = H;
    while (top < H && !memcmp(before + top * ROW, buffer + top * ROW, ROW)) top++;
    if (top == H) return;
    while (!memcmp(before + (bottom - 1) * ROW, buffer + (bottom - 1) * ROW, ROW)) bottom--;
    const size_t size = (bottom - top) * ROW;
    bool lighter = false;
    auto *white = static_cast<uint8_t *>(ps_malloc(size)), *ink = static_cast<uint8_t *>(ps_malloc(size));
    if (white && ink) {
        for (size_t i = 0; i < size; i++) {
            uint8_t was = before[top * ROW + i], is = buffer[top * ROW + i];
            if (dark) was = ~was, is = ~is;
            white[i] = ink[i] = 0xFF;               // leaves both pixels alone
            for (uint8_t half : {0x0F, 0xF0}) {
                if ((is & half) == (was & half)) continue;
                if ((is & half) > (was & half)) {
                    white[i] &= ~half;
                    lighter = true;
                }
                ink[i] = (ink[i] & ~half) | (is & half);
            }
        }
        if (rotated) {
            turn(white, size);
            turn(ink, size);
        }
        Rect_t area = {.x = 0, .y = rotated ? H - bottom : top, .width = W, .height = bottom - top};
        const Step doing = Guard::doing(DRAWING);
        powerOn();
        if (lighter) epd_draw_image(area, white, WHITE_ON_WHITE);
        epd_draw_image(area, ink, BLACK_ON_WHITE);
        Board::rest();
        Guard::doing(doing);
    }
    free(white);
    free(ink);
}

void Board::message(Icon icon, const String &title, const String &text) {
    if (!frame()) return;
    State none;
    Screen(buffer, none, 0).drawMessage(icon, title.c_str(), text.c_str());
    show();
}

bool Board::buttonDown() { return digitalRead(BUTTON) == LOW; }

Button Board::pressed() { return pressSeen != NO_BUTTON ? pressSeen : buttonDown() && !jammed ? BOARD_BUTTON : NO_BUTTON; }

Button Board::wokenBy() {
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1) return NO_BUTTON;
    const uint64_t pins = esp_sleep_get_ext1_wakeup_status();
    for (int i = 0; i < CASE_COUNT; i++) {
        if (pins >> CASE_PINS[i] & 1) return CASE_BUTTONS[i];
    }
    return BOARD_BUTTON;
}

void Board::forgetPress() {
    delay(50);                                      // the contacts bounce
    pressSeen = NO_BUTTON;
}

static uint8_t toBcd(int v) { return v / 10 << 4 | v % 10; }
static int fromBcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

// The pull-ups of this bus are on the supply of the screen. Without it every
// request would hang for a second.
static void openClockBus() {
    powerOn();
    delay(10);
    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setTimeOut(50);
}

// UTC, or 0 if the chip does not answer or has lost power.
static uint32_t readClockChip() {
    uint8_t r[7];
    openClockBus();
    Wire.beginTransmission(CLOCK_ADDRESS);
    Wire.write((uint8_t)2);
    int error = Wire.endTransmission();
    if (!error && Wire.requestFrom(CLOCK_ADDRESS, 7) != 7) error = 4;           // another fault
    const bool ok = !error;
    for (uint8_t &v : r) v = ok ? Wire.read() : 0;
    Wire.end();
    if (ok && r[0] & 0x80) error = 100;
    RTC_DATA_ATTR static int noted = 0;             // this runs every minute
    if (error && error != noted) Journal::write(NO_CLOCK_CHIP, error);
    noted = error;
    if (!ok || r[0] & 0x80) return 0;

    char iso[24];
    snprintf(iso, sizeof(iso), "20%02d-%02d-%02dT%02d:%02d", fromBcd(r[6]), fromBcd(r[5] & 0x1F),
             fromBcd(r[3] & 0x3F), fromBcd(r[2] & 0x3F), fromBcd(r[1] & 0x7F));
    Minutes m = parseTime(iso);
    return m == NEVER ? 0 : m * 60u + fromBcd(r[0] & 0x7F);
}

void Board::setClock(uint32_t utc) {
    timeval tv{(time_t)utc, 0};
    settimeofday(&tv, nullptr);
}

int Board::saveClock() {
    uint32_t utc = clock();
    Minutes m = utc / 60;
    Date d = dateOf(m);
    const uint8_t registers[] = {0, 0, toBcd(utc % 60), toBcd(m % 60), toBcd(m % DAY / 60),
                                 toBcd(d.day), (uint8_t)((d.weekday + 1) % 7), toBcd(d.month), toBcd(d.year % 100)};
    openClockBus();
    Wire.beginTransmission(CLOCK_ADDRESS);
    Wire.write((uint8_t)0);
    Wire.write(registers, sizeof(registers));
    const int error = Wire.endTransmission();
    Wire.end();
    return error;
}

uint32_t Board::clock() {
    time_t now = time(nullptr);
    return now > 1700000000 ? now : 0;
}

void Board::begin() {
    rtc_gpio_deinit(BUTTON);
    pinMode(BUTTON, INPUT_PULLUP);
    if (!isLow(BUTTON)) jammed = false;
    attachInterrupt(BUTTON, onPress, FALLING);
    for (gpio_num_t pin : CASE_PINS) {
        rtc_gpio_deinit(pin);
        pinMode(pin, INPUT_PULLUP);                 // not connected reads as not pressed
    }
    delayMicroseconds(200);
    const bool afterSleep = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED;
    const Button woken = wokenBy();
    for (int i = 0; i < CASE_COUNT; i++) {
        const bool low = isLow(CASE_PINS[i]);
        if (!low) stuck[i] = false;
        else if (!afterSleep) stuck[i] = true;
        else if (!stuck[i] && woken != CASE_BUTTONS[i]) pressSeen = CASE_BUTTONS[i];    // just as the board woke up
        attachInterruptArg(CASE_PINS[i], onCaseEdge, (void *)i, CHANGE);
    }
    for (gpio_num_t pin : {SHIFT_DATA, SHIFT_CLOCK, SHIFT_STROBE}) gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    connectScreen();                                // epd_init() would do it anyway, but roughly
    epd_init();
    // The processor's own clock drifts in deep sleep: correct it by the chip.
    if (uint32_t utc = readClockChip()) setClock(utc);
}

float Board::batteryVolts() {
    // The divider is powered together with the screen. GPIO14 is on ADC2,
    // which Wi-Fi also uses: call this only while Wi-Fi is off.
    powerOn();
    delay(10);
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATTERY_ADC);
    float volts = mv / 8 * 2 / 1000.0f;
    return volts < 2.5f ? 0 : volts;
}

// Rough LiPo curve, good enough for a "charge me" hint.
int Board::batteryPercent(float volts) {
    static const float CURVE[][2] = {{3.3f, 0}, {3.6f, 10}, {3.7f, 25}, {3.8f, 50}, {3.95f, 75}, {4.2f, 100}};
    // The board cannot see the cable itself. But only while charging, or with no
    // battery at all, is the voltage as high as this.
    if (volts <= 0 || volts > 4.15f) return -1;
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
    // While it is down it would wake the board at once. One that never comes up is left out.
    for (uint32_t start = millis(); !jammed && buttonDown() && millis() - start < 20000;) delay(20);
    const bool wasJammed = jammed;
    jammed = buttonDown();
    if (jammed && !wasJammed) Journal::write(TROUBLE, BUTTON_STUCK, BUTTON);
    uint64_t pins = jammed ? 0 : 1ULL << BUTTON;
    if (jammed && !seconds) seconds = 3600;
    for (int i = 0; i < CASE_COUNT; i++) {
        // One that stays low would wake the board at once, for ever: leave it out.
        for (uint32_t start = millis(); !stuck[i] && isLow(CASE_PINS[i]) && millis() - start < 3000;) delay(20);
        const bool wasStuck = stuck[i];
        stuck[i] = isLow(CASE_PINS[i]);
        if (stuck[i] && !wasStuck) Journal::write(TROUBLE, BUTTON_STUCK, CASE_PINS[i]);
        if (!stuck[i]) pins |= 1ULL << CASE_PINS[i];
    }
    Board::rest();
    usbPort(false);                                 // until RESET: survives deep sleep
    if (seconds) esp_sleep_enable_timer_wakeup(seconds * 1000000ULL);
    if (pins) esp_sleep_enable_ext1_wakeup(pins, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keeps the pull-up alive
    if (jammed) rtc_gpio_pullup_dis(BUTTON);        // or a current would flow all the time
    else rtc_gpio_pullup_en(BUTTON);
    rtc_gpio_pulldown_dis(BUTTON);
    for (int i = 0; i < CASE_COUNT; i++) {
        rtc_gpio_pulldown_dis(CASE_PINS[i]);
        if (stuck[i]) rtc_gpio_pullup_dis(CASE_PINS[i]);    // or a current would flow all the time
        else rtc_gpio_pullup_en(CASE_PINS[i]);
    }
    esp_deep_sleep_start();
}
