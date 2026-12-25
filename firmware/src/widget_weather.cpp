#include "widget.h"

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

// The next hours, and below them the next days, as many as the width takes.
static int block(View &v, int y, int bottom, Span c) {
    const Weather &w = v.s.weather;
    auto centered = [&v](int middle, int base, const std::string &str, const Font &font, int level) {
        v.text(middle - textWidth(str, font) / 2, base, str, font, level);
    };
    int width = c.x1 - c.x0, n = std::max(width / 110, 1);
    for (int i = 0; i < n; i++) {
        Minutes at = (v.now / 60 + 1 + i * 2) * 60;
        const Weather::Hour *h = w.hour(at);
        if (!h) break;
        int middle = c.x0 + width * (2 * i + 1) / (2 * n);
        std::string label = v.options.hours12 ? format("%d %s", hour12(at), half(at)) : format("%02d", at % DAY / 60);
        centered(middle, y + 40, label, medium24, GRAY);
        v.icon(middle - 18, y + 54, iconOf(h->code, h->light), 3);
        centered(middle, y + 120, degrees(h->degrees), bold26, BLACK);
    }
    if (y + 242 > bottom) return y + 130;

    v.fill(c.x0, y + 139, c.x1 + 1, y + 140, LIGHT);
    n = std::max((width + 20) / 180, 1);
    for (int i = 0; i < n; i++) {
        const Weather::Day *d = w.day(v.now + (i + 1) * DAY);
        if (!d) break;
        int x = c.x0 + (width + 20) * i / n, end = c.x0 + (width + 20) * (i + 1) / n - 36;
        if (i) v.fill(x - 18, y + 156, x - 16, y + 244, LIGHT);
        v.text(x, y + 176, v.shortWeekday(v.now + (i + 1) * DAY), bold26);
        if (d->rain >= 20) v.text(end, y + 176, format("%d%%", d->rain), medium24, GRAY, true);
        v.icon(x, y + 192, iconOf(d->code, true), 4);
        v.text(x + 66, y + 212, degrees(d->high), bold26);
        v.text(x + 66, y + 242, degrees(d->low), medium24, GRAY);
    }
    return y + 244;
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
    .name = NAME,
    .place = Widget::STAND_IN,
    .hasBlock = known,
    .block = block,
    .height = nullptr,
    .corner = corner,
    .hasPage = known,
    .page = page,
    .silent = nullptr,
    .problems = nullptr,
    .tell = nullptr,
};
