#include "board/guard.h"

#include <Arduino.h>
#include <esp_timer.h>

static constexpr uint32_t LIMIT_MS = 3 * 60 * 1000;
static constexpr int MOST = 3;

// Neither a restart nor deep sleep clears this memory, only a power cut or RST.
static constexpr uint32_t VALID = 0x6A11D0C6;
RTC_NOINIT_ATTR static struct {
    uint32_t valid;
    int32_t bad;
    bool hung;
    Step doing;
} memory;

static volatile uint32_t fedAt = 0;
static bool wasHung = false;
static Step before = NOTHING;

void Guard::begin() {
    const esp_reset_reason_t reason = esp_reset_reason();
    if (memory.valid != VALID || reason == ESP_RST_POWERON) memory = {VALID, 0, false, NOTHING};
    wasHung = memory.hung;
    memory.hung = false;
    before = memory.doing;
    memory.doing = NOTHING;
    const bool crashed = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT ||
                         reason == ESP_RST_WDT || reason == ESP_RST_BROWNOUT;
    if (crashed || wasHung) memory.bad++;

    feed();
    const esp_timer_create_args_t args = {[](void *) {
        const uint32_t fed = fedAt;                 // read first: the other core may be feeding right now
        if (millis() - fed < LIMIT_MS) return;
        memory.hung = true;
        esp_restart();
    }, nullptr, ESP_TIMER_TASK, "guard", true};
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 5 * 1000000ULL));
}

void Guard::feed() { fedAt = millis(); }
void Guard::allWell() { memory.bad = 0; }
bool Guard::helpless() { return memory.bad >= MOST; }
int Guard::badStarts() { return memory.bad; }
void Guard::tryOnceMore() { memory.bad = MOST - 1; }
Step Guard::doing(Step what) {
    const Step last = memory.doing;
    memory.doing = what;
    return last;
}
Step Guard::wasDoing() { return before; }
bool Guard::hung() { return wasHung; }
