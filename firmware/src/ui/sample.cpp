#include "ui/sample.h"

#include <string.h>

static void sampleWeather(Weather &w, Minutes now) {
    static const uint8_t CODES[] = {3, 61, 2, 0, 71, 2, 0};     // of the WMO: clouds, rain, some sun ...
    w = Weather();
    w.at = now;
    w.firstHour = now / 60 * 60;
    w.firstDay = now / DAY * DAY;
    w.hourCount = Weather::HOURS;
    w.dayCount = Weather::DAYS;
    for (int i = 0; i < Weather::HOURS; i++) {
        const int hour = (w.firstHour / 60 + i) % 24;
        const int16_t degrees = 12 - (hour > 14 ? hour - 14 : 14 - hour) / 2;
        w.hours[i] = {degrees, CODES[i / 4 % 7], hour >= 7 && hour < 19};
    }
    for (int i = 0; i < Weather::DAYS; i++) {
        const int16_t low = 5 + i % 3;
        w.days[i] = {low, static_cast<int16_t>(low + 7), CODES[i % 7], static_cast<int8_t>(i == 1 ? 70 : 0), 7 * 60, 19 * 60};
    }
}

void addSamples(State &s, Minutes now) {
    const bool ru = s.options.russian;
    const Screen screen(nullptr, s, now);
    for (const Widget *w : WIDGETS) {
        if (!(s.options.*w->on) || s.options.main.find(std::string(" ") + w->key) == std::string::npos || w->hasBlock(screen)) continue;
        if (w == &CALENDAR_WIDGET) {
            const Minutes hour = now / 60 * 60, tomorrow = now / DAY * DAY + DAY;
            s.calendar = {{hour, hour + 60, false, ru ? "Созвон" : "Team call"},
                          {tomorrow + 10 * 60, tomorrow + 11 * 60, false, ru ? "Стоматолог" : "Dentist"},
                          {tomorrow + 18 * 60, tomorrow + 20 * 60, false, ru ? "Ужин с Анной" : "Dinner with Anna"}};
        } else if (w == &PRINTER_WIDGET) {
            Slot spool;
            spool.type = "PLA";
            spool.shade = 8;
            spool.grams = 640;
            spool.active = true;
            Ams ams;
            ams.slots = {spool};
            Printer &p = s.printer;
            p = Printer();
            p.status = Printer::PRINTING;
            p.job = ru ? "подставка" : "desk_stand";
            p.percent = 40;
            p.layer = 80;
            p.layers = 200;
            p.nozzle = 220;
            p.bed = 55;
            p.doneAt = now + 95;
            p.ams = {ams};
        } else if (w == &MAIL_WIDGET) {
            s.mail = {{ru ? "личная" : "personal", 3}, {ru ? "рабочая" : "work", 12}};
            if (s.letters.empty()) {
                s.letters = {{now - 25, ru ? "Анна" : "Anna", ru ? "Счёт" : "Invoice", s.mail[1].name},
                             {now - 96, ru ? "Магазин" : "Shop", ru ? "Заказ отправлен" : "Your order has shipped", s.mail[0].name}};
            }
        } else if (w == &WEATHER_WIDGET) {
            sampleWeather(s.weather, now);
        } else if (w == &CLAUDE_WIDGET) {
            Session waits, works;
            waits.is = Session::WAITS;
            waits.since = now - 4;
            strcpy(waits.project, "desk-organizer");
            works.is = Session::WORKS;
            works.since = now - 25;
            strcpy(works.project, "blog");
            s.sessions = Sessions();
            s.sessions.at = now;
            s.sessions.waiting = 1;
            s.sessions.list[s.sessions.count++] = waits;
            s.sessions.list[s.sessions.count++] = works;
            (s.options.claude ? s.ownUsage : s.usage) = {true, {42, now + 130}, {63, now + 3 * DAY}, NEVER};
        }
    }
}

void bitmapHeader(uint8_t (&out)[BITMAP_HEADER], bool dark) {
    memset(out, 0, sizeof(out));
    auto put = [&](int at, uint32_t value) { for (int i = 0; i < 4; i++) out[at + i] = value >> (8 * i); };
    out[0] = 'B';
    out[1] = 'M';
    put(2, BITMAP_HEADER + FRAME_BYTES);
    put(10, BITMAP_HEADER);
    put(14, 40);
    put(18, W);
    put(22, -H);                                    // from top to bottom
    out[26] = 1;
    out[28] = 4;                                    // bits per pixel
    put(34, FRAME_BYTES);
    put(46, 16);
    // The theme turns black and white around on the way to the screen, see Board::show().
    for (int i = 0; i < 16; i++) memset(out + 54 + 4 * i, (dark ? 15 - i : i) * 17, 3);
}

// There the left one of two pixels is in the high half.
void toBitmap(uint8_t *frame) {
    for (int i = 0; i < FRAME_BYTES; i++) frame[i] = frame[i] << 4 | frame[i] >> 4;
}
