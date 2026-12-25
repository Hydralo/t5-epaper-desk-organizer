#include "ui/widgets/widget.h"

#include <stdlib.h>

#include <algorithm>

static const Text FEELS = {"feels like %s", "ощущается %s"};
static const Text WIND = {"wind %d %s", "ветер %d %s"};
static const Text CREDIT = {"Weather data by Open-Meteo.com", "Weather data by Open-Meteo.com"};
static const Text NAME = {"Weather", "Погода"};

// In the order of Sky.
static const char *const SKY_EN[] = {"Clear", "Partly cloudy", "Cloudy", "Fog", "Drizzle", "Rain", "Snow", "Thunderstorm"};
static const char *const SKY_RU[] = {"Ясно", "Переменная облачность", "Облачно", "Туман", "Морось", "Дождь", "Снег", "Гроза"};

static std::string degrees(int value) { return format(value < 0 ? "−%d°" : "%d°", abs(value)); }

// For number().
static std::string bigDegrees(int value) { return format("%do", value); }

// Now, under the date.
static void corner(View &v, int x, int y) {
    const Weather::Hour &h = *v.s.weather.hour(v.now);
    const Weather::Day &d = *v.s.weather.day(v.now);
    v.icon(x, y, iconOf(h.code, h.light), 6);
    v.number(x + 88, y - 2, bigDegrees(h.degrees), 6);
    v.text(x + 88, y + 70, degrees(d.low) + " … " + degrees(d.high), medium24, GRAY);
}

static std::string hourText(const View &v, Minutes at) {
    return v.options.hours12 ? format("%d %s", hour12(at), half(at)) : format("%02d:00", at % DAY / 60);
}

// The next hours, and below them the next days, as many as the width takes.
static void block(View &v, int y, int bottom, Span c) {
    const Weather &w = v.s.weather;
    const int width = c.x1 - c.x0;
    const bool narrow = width <= COLUMN;
    // In a column three of them have to reach as far as five do in two.
    const int n = narrow ? 3 : width / 110, step = narrow ? 3 : 2, first = narrow ? 3 : 1;
    if (bottom - y < ONE_LINE) {
        const Minutes at = (v.now / 60 + first) * 60;
        const Weather::Hour *h = w.hour(at);
        if (h) v.heading(y + 40, c, iconOf(h->code, h->light), hourText(v, at), degrees(h->degrees), true);
        return;
    }
    auto centered = [&v](int middle, int base, const std::string &str, const Font &font, int level) {
        v.text(middle - textWidth(str, font) / 2, base, str, font, level);
    };
    for (int i = 0; i < n; i++) {
        const Minutes at = (v.now / 60 + first + i * step) * 60;
        const Weather::Hour *h = w.hour(at);
        if (!h) break;
        const int middle = c.x0 + width * (2 * i + 1) / (2 * n);
        centered(middle, y + 40, hourText(v, at), medium24, GRAY);
        v.icon(middle - 18, y + 54, iconOf(h->code, h->light), 3);
        centered(middle, y + 120, degrees(h->degrees), bold26, BLACK);
    }
    if (bottom - y <= HALF) return;

    v.fill(c.x0, y + 139, c.x1 + 1, y + 140, LIGHT);
    if (narrow) {
        for (int i = 1, at = y + 174; i <= 3 && at <= bottom; i++, at += 38) {
            const Minutes day = v.now + i * DAY;
            const Weather::Day *d = w.day(day);
            if (!d) break;
            v.text(c.x0, at, v.shortWeekday(day), bold26);
            v.icon(c.x0 + 70, at - 22, iconOf(d->code, true), 2);
            if (d->rain >= 20) v.text(c.x0 + 104, at, format("%d%%", d->rain), medium24, GRAY);
            v.text(c.x1, at, degrees(d->low), medium24, GRAY, true);
            v.text(c.x1 - 62, at, degrees(d->high), bold26, BLACK, true);
        }
        return;
    }
    if (y + 242 > bottom) return;
    const int days = std::max((width + 20) / 180, 1);
    for (int i = 0; i < days; i++) {
        const Weather::Day *d = w.day(v.now + (i + 1) * DAY);
        if (!d) break;
        int x = c.x0 + (width + 20) * i / days, end = c.x0 + (width + 20) * (i + 1) / days - 36;
        if (i) v.fill(x - 18, y + 156, x - 16, y + 244, LIGHT);
        v.text(x, y + 176, v.shortWeekday(v.now + (i + 1) * DAY), bold26);
        if (d->rain >= 20) v.text(end, y + 176, format("%d%%", d->rain), medium24, GRAY, true);
        v.icon(x, y + 192, iconOf(d->code, true), 4);
        v.text(x + 66, y + 212, degrees(d->high), bold26);
        v.text(x + 66, y + 242, degrees(d->low), medium24, GRAY);
    }
}

static void page(View &v) {
    const Weather &w = v.s.weather;
    const Weather::Hour &h = *w.hour(v.now);
    const Weather::Day &d = *w.day(v.now);
    const char *sky = (v.options.russian ? SKY_RU : SKY_EN)[skyOf(h.code)];
    // Open-Meteo asks for this line: https://open-meteo.com/en/licence
    v.title(iconOf(h.code, h.light), sky, v.t(CREDIT));
    v.number(M, 122, bigDegrees(h.degrees), 12);

    // The sun, from right to left.
    int x = W - M;
    const std::pair<Icon, int> sun[] = {{ICON_SUNSET, d.sunset}, {ICON_SUNRISE, d.sunrise}};
    for (const auto &event : sun) {
        if (event.second < 0) continue;                                  // polar day or night
        x -= v.text(x, 204, v.clockText(event.second), bold26, BLACK, true) + 46;
        v.icon(x, 180, event.first, 3);
        x -= 24;
    }
    // What was measured belongs to the time of the forecast.
    if (v.now - w.at < 90 && v.now >= w.at) {
        const char *unit = w.fahrenheit ? "mph" : v.options.russian ? "м/с" : "m/s";
        std::string line = format(v.t(FEELS), degrees(w.feels).c_str()) + "    " + format(v.t(WIND), w.wind, unit);
        line += "    " + format(v.t(HUMIDITY), w.humidity);
        v.text(W - M, 148, line, medium26, GRAY, true);
    }
    v.text(x, 204, v.s.place, medium26, GRAY, true, x - M - 300);
    v.fill(M, 235, W - M + 1, 236, LIGHT);
    block(v, 236, 492, {M, W - M});
}

static bool known(const View &v) { return v.s.weather.known(v.now); }

const Widget WEATHER_WIDGET = {
    .key = "weather",
    .name = NAME,
    .place = Widget::STAND_IN,
    .on = &Options::weather,
    .hasBlock = known,
    .block = block,
    .spreads = [](const View &) { return true; },
    .corner = corner,
    .hasPage = known,
    .page = page,
    .silent = nullptr,
    .problems = nullptr,
    .tell = nullptr,
};
