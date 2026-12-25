#include "screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "version.h"

static constexpr int M = 28;                        // margin, leaves room for the bezel
static constexpr int GAP = 32, COLUMN = (W - 2 * M - 2 * GAP) / 3;
static constexpr int FOOT_Y = 519;                  // middle of the line with the pages and the power
static constexpr int TOAST_Y = TOAST.y, TOAST_H = TOAST.h;
static constexpr int BLACK = 0, GRAY = 4, LIGHT = 11, WHITE = 15;

enum { TODAY, TOMORROW, ALL_DAY, MORE, PRINTER, PREPARING, PAUSED, FAILED, FINISHED, DONE_AT, LAYER, SESSION, WEEK,
       RESETS, CALENDAR, MAIL, NOTHING, WAITING, BATTERY, CHARGE, NOT_UPDATED, NO_DATA,
       ALSO_TOMORROW, NOT_PRINTING, EMPTY, NOZZLE, BED, CHAMBER, HUMIDITY, DRYING,
       HOLDER, GRAMS, FEELS, WIND, CREDIT, ONLY_CLOCK, ADD_SOURCES,
       IS_OUT, INSTALL_IT, NOT_INSTALLED, OLD_IS_BACK, DID_NOT_WORK, INSTALLED, WORKS, A_NEW_ONE,
       MENU, VERSION_NOW, INSTALL_NOW, GET_DATA, UPDATED_AT, UPDATING, SETTINGS, ON_PHONE, COLORS, LIGHT_COLORS, DARK_COLORS,
       NIGHT_PAUSE, OFF, ON, SCREEN_LANGUAGE, THIS_LANGUAGE, UPSIDE_DOWN, GO_BACK, PRESS, HOLD,
       INSTALLING, KEEP_CABLE, CHECKING,
       UNREAD, NO_SUBJECT, MAIL_CONNECTED,
       CASE_ADD_SOURCES, CASE_INSTALL_IT, NOTICES, NO_MAIL, CHOOSE };

static const char *const EN[] = {
    "Today", "Tomorrow", "all day", "+%d more", "Printer", "Preparing", "Paused", "Print failed", "Print finished",
    "done at %s", "layer %d of %d", "5 hours", "Week", "resets %s", "Calendar", "Mail", "Nothing planned",
    "Claude is waiting", "Battery %d%%", "connect a charger",
    "Not updated", "No data", "tomorrow %d", "not printing", "empty", "nozzle %d°", "bed %d°", "chamber %d°",
    "humidity %d%%", "drying, %d:%02d left", "External", "%d g",
    "feels like %s", "wind %d %s", "Weather data by Open-Meteo.com", "Only the clock", "hold the button for 3 s to add more",
    "Version %s", "is out, hold the button for 3 s to install it", "Not installed", "The old version is back", "%s did not work",
    "Updated", "version %s works", "The new version",
    "Menu", "version %s", "Install version %s", "Get new data now", "updated at %s", "updating…", "Settings", "on a phone or a computer",
    "Colors", "black on white", "white on black", "No updates at night", "off", "on", "Language", "English", "Upside down", "Back",
    "Press: next", "Hold: choose",
    "Installing %s", "Leave the cable in if there is one. The board restarts by itself.", "Checking every single byte",
    "%d unread", "No subject", "Mail works",
    "add more in the settings", "is out, install it from the menu", "Notifications", "Mail not updated", "choose"};

static const char *const RU[] = {
    "Сегодня", "Завтра", "день", "ещё %d", "Принтер", "Подготовка", "Пауза", "Ошибка печати", "Печать готова",
    "готово в %s", "слой %d из %d", "5 часов", "Неделя", "сброс %s", "Календарь", "Почта", "Ничего не запланировано",
    "Claude ждёт", "Батарея %d%%", "подключи зарядку",
    "Нет обновления", "Нет данных", "завтра %d", "не печатает", "пусто", "сопло %d°", "стол %d°", "камера %d°",
    "влажность %d%%", "сушка, ещё %d:%02d", "Внешняя", "%d г",
    "ощущается %s", "ветер %d %s", "Weather data by Open-Meteo.com", "Только часы", "держи кнопку 3 с, чтобы добавить ещё",
    "Версия %s", "вышла, держи кнопку 3 с, чтобы установить", "Не установлено", "Вернулась старая версия", "%s не заработала",
    "Обновлено", "версия %s работает", "Новая версия",
    "Меню", "версия %s", "Установить версию %s", "Обновить данные", "обновлено в %s", "обновляю…", "Настройки", "с телефона или компьютера",
    "Цвета", "чёрным по белому", "белым по чёрному", "Ночью не обновлять", "выкл", "вкл", "Язык", "Русский", "Вверх ногами", "Назад",
    "Нажать: дальше", "Держать: выбрать",
    "Установка %s", "Кабель, если он подключён, не вынимай. Плата перезапустится сама.", "Проверяю каждый байт",
    "непрочитанных: %d", "Без темы", "Почта подключена",
    "добавь ещё в настройках", "вышла, установи её из меню", "Уведомления", "Почта не обновлена", "выбрать"};

// Something to read while an update runs. Not to be taken seriously.
static const char *const MOODS_EN[] = {
    "Asking GitHub nicely", "Reticulating splines", "Herding electrons", "Counting ones, then zeros",
    "Teaching pixels to hold still", "Blaming the cache", "Aligning bits with a ruler", "Topping up the gray ink",
    "Untangling the Wi-Fi", "Reading the manual, finally", "Convincing the compiler it was right", "Turning it off and on again",
    "Moving semicolons around", "Feeding the watchdog"};
static const char *const MOODS_RU[] = {
    "Вежливо прошу GitHub", "Ретикулирую сплайны", "Пасу электроны", "Считаю единицы, потом нули",
    "Учу пиксели стоять смирно", "Виню во всём кэш", "Выравниваю биты по линейке", "Доливаю серых чернил",
    "Распутываю Wi-Fi", "Наконец-то читаю инструкцию", "Мирюсь с компилятором", "Выключаю и включаю обратно",
    "Переставляю точки с запятой", "Кормлю сторожевого пса"};
constexpr unsigned MOODS = sizeof(MOODS_EN) / sizeof(*MOODS_EN);
static_assert(MOODS == sizeof(MOODS_RU) / sizeof(*MOODS_RU), "one is not translated");

// In the order of Sky.
static const char *const SKY_EN[] = {"Clear", "Partly cloudy", "Cloudy", "Fog", "Drizzle", "Rain", "Snow", "Thunderstorm"};
static const char *const SKY_RU[] = {"Ясно", "Переменная облачность", "Облачно", "Туман", "Морось", "Дождь", "Снег", "Гроза"};
static const char *const DAYS_EN[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const DAYS_RU[] = {"Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота", "Воскресенье"};
static const char *const SHORT_EN[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const SHORT_RU[] = {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
static const char *const MONTHS_EN[] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                        "September", "October", "November", "December"};
static const char *const MONTHS_RU[] = {"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа",
                                        "сентября", "октября", "ноября", "декабря"};

template <typename... Args>
static std::string format(const char *pattern, Args... args) {
    char out[96];
    snprintf(out, sizeof(out), pattern, args...);
    return out;
}

// --- text ------------------------------------------------------------------

static uint32_t nextCode(const char *&p) {
    uint8_t c = *p++;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t code = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : more == 1 ? c & 0x1F : c;
    while (more-- && (*p & 0xC0) == 0x80) code = code << 6 | (*p++ & 0x3F);
    return code;
}

// Characters the font lacks, such as emoji, are left out.
static const Glyph *find(const Font &font, uint32_t code) {
    const Glyph *end = font.glyphs + font.count;
    const Glyph *g = std::lower_bound(font.glyphs, end, code, [](const Glyph &a, uint32_t c) { return a.code < c; });
    return g != end && g->code == code ? g : nullptr;
}

static int textWidth(const std::string &str, const Font &font) {
    int w = 0;
    for (const char *p = str.c_str(); *p;) {
        const Glyph *g = find(font, nextCode(p));
        if (g) w += g->advance;
    }
    return (w + 8) / 16;
}

static std::string fit(std::string str, const Font &font, int width) {
    if (textWidth(str, font) <= width) return str;
    while (!str.empty()) {
        while (!str.empty() && (str.back() & 0xC0) == 0x80) str.pop_back();     // the tail of a UTF-8 character
        if (!str.empty()) str.pop_back();
        while (!str.empty() && str.back() == ' ') str.pop_back();
        if (textWidth(str + "…", font) <= width) break;
    }
    return str + "…";
}

// Splits at a space so that the first line fits; false if one line is enough
// or there is no good place.
static bool twoLines(const std::string &str, const Font &font, int width, std::string &a, std::string &b) {
    if (textWidth(str, font) <= width) return false;
    for (size_t at = str.rfind(' '); at != std::string::npos && at > 0; at = str.rfind(' ', at - 1)) {
        a = str.substr(0, at);
        if (textWidth(a, font) <= width) {
            b = str.substr(at + 1);
            return true;
        }
    }
    return false;
}

int Screen::text(int x, int y, const std::string &str, const Font &font, int level, bool right, int width) {
    std::string shown = width ? fit(str, font, width) : str;
    int w = textWidth(shown, font);
    int pen = (right ? x - w : x) * 16;
    for (const char *p = shown.c_str(); *p;) {
        const Glyph *g = find(font, nextCode(p));
        if (!g) continue;
        int gx = (pen + 8) / 16 + g->left, gy = y - g->top;
        const uint8_t *src = font.pixels + g->offset;
        for (int i = 0; i < g->width * g->height; i++) {
            int ink = i & 1 ? src[i / 2] >> 4 : src[i / 2] & 15;
            int xx = gx + i % g->width, yy = gy + i / g->width;
            if (!ink || xx < 0 || xx >= W || yy < 0 || yy >= H) continue;
            uint8_t &cell = px[(yy * W + xx) / 2];
            int shift = xx & 1 ? 4 : 0, under = cell >> shift & 15;
            int v = (under * (15 - ink) + level * ink + 7) / 15;
            cell = (cell & (0xF0 >> shift)) | v << shift;
        }
        pen += g->advance;
    }
    return w;
}

// --- shapes: x1 and y1 are outside --------------------------------------------

static void fillImage(uint8_t *px, int stride, int x0, int y0, int x1, int y1, int level) {
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            uint8_t &cell = px[y * stride + x / 2];
            cell = x & 1 ? (cell & 0x0F) | level << 4 : (cell & 0xF0) | level;
        }
    }
}

void Screen::fill(int x0, int y0, int x1, int y1, int level) {
    fillImage(px, W / 2, std::max(x0, 0), std::max(y0, 0), std::min(x1, W), std::min(y1, H), level);
}

void Screen::frameRect(int x0, int y0, int x1, int y1, int width) {
    fill(x0, y0, x1, y0 + width, BLACK);
    fill(x0, y1 - width, x1, y1, BLACK);
    fill(x0, y0, x0 + width, y1, BLACK);
    fill(x1 - width, y0, x1, y1, BLACK);
}

// A cell of a clock, a big number or an icon. Big ones leave a gap.
static int cellSize(int pitch) { return pitch - pitch / 9; }

void Screen::icon(int x, int y, Icon icon, int pitch, int level) {
    int size = cellSize(pitch);
    for (int r = 0; r < ICON_CELLS; r++) {
        for (int c = 0; c < ICON_CELLS; c++) {
            if (ICONS[icon][r][c] == '#') fill(x + c * pitch, y + r * pitch, x + c * pitch + size, y + r * pitch + size, level);
        }
    }
}

// Rounded to whole cells, but the first one means "more than nothing" and the last one "all".
void Screen::bar(int x0, int y, int x1, int percent, int height, int cells, bool inverted) {
    const int gap = 3, room = x1 - x0 + gap;
    percent = std::min(std::max(percent, 0), 100);
    int full = percent == 0 ? 0 : percent == 100 ? cells : std::min(std::max((percent * cells + 50) / 100, 1), cells - 1);
    for (int i = 0; i < cells; i++) {
        int level = i < full ? (inverted ? WHITE : BLACK) : (inverted ? GRAY : LIGHT);
        fill(x0 + room * i / cells, y, x0 + room * (i + 1) / cells - gap, y + height, level);
    }
}

// The line above a block: what it is, and on the right what matters about it.
void Screen::heading(int y, Span c, Icon what, const std::string &name, const std::string &note, bool strong) {
    int room = c.x1 - c.x0 - 34;
    if (!note.empty()) room -= text(c.x1, y, note, strong ? bold24 : medium24, strong ? BLACK : GRAY, true) + 10;
    if (room >= -10) icon(c.x0, y - 21, what, 2);
    // "done at Wed 10:05 PM" leaves no place for the name; the icon tells enough.
    if (textWidth(name, medium24) <= room) text(c.x0 + 34, y, name, medium24, GRAY);
}

// The same for a whole page.
void Screen::title(Icon what, const std::string &name, const std::string &note, bool strong) {
    int w = text(W - M, 70, note, strong ? bold26 : medium26, strong ? BLACK : GRAY, true);
    icon(M, 30, what, 4);
    text(M + 66, 70, name, bold44, BLACK, false, W - 2 * M - 66 - w - 24);
    fill(M, 99, W - M + 1, 101, BLACK);
}

// --- words -----------------------------------------------------------------

const char *Screen::t(int id) const { return (s.options.russian ? RU : EN)[id]; }

static int hour12(Minutes at) { return (at % DAY / 60 + 11) % 12 + 1; }

static const char *half(Minutes at) { return at % DAY < DAY / 2 ? "AM" : "PM"; }

std::string Screen::clockText(Minutes at) const {
    if (s.options.hours12) return format("%d:%02d %s", hour12(at), at % 60, half(at));
    return format("%02d:%02d", at % DAY / 60, at % 60);
}

// For the narrow column of times in the calendar: 4:05p.
std::string Screen::shortClock(Minutes at) const {
    if (s.options.hours12) return format("%d:%02d%c", hour12(at), at % 60, at % DAY < DAY / 2 ? 'a' : 'p');
    return clockText(at);
}

std::string Screen::weekday(Minutes at) const {
    int day = dateOf(at).weekday;
    return (s.options.russian ? DAYS_RU : DAYS_EN)[day];
}

std::string Screen::shortWeekday(Minutes at) const {
    // Not SHORT_EN[dateOf(at).weekday] in one go: g++ 13 miscompiles that.
    int day = dateOf(at).weekday;
    return (s.options.russian ? SHORT_RU : SHORT_EN)[day];
}

std::string Screen::date(Minutes at) const {
    Date d = dateOf(at);
    return format("%d %s", d.day, (s.options.russian ? MONTHS_RU : MONTHS_EN)[d.month - 1]);
}

// A time, with the weekday if it is not today.
std::string Screen::when(Minutes at) const {
    if (at / DAY == now / DAY) return clockText(at);
    return shortWeekday(at) + " " + clockText(at);
}

// --- clock -----------------------------------------------------------------

// 5x7 dots, a row per number, the left dot in the highest bit.
static const uint8_t DIGITS[10][7] = {
    {14, 17, 17, 17, 17, 17, 14}, {4, 12, 4, 4, 4, 4, 14},     {14, 17, 1, 6, 8, 16, 31},  {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},  {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
};

static const uint8_t PERCENT[7] = {24, 25, 2, 4, 8, 19, 3};

// A number in the digits of the clock, with a minus, % and ° (write it as 'o').
void Screen::number(int x, int y, const std::string &str, int pitch) {
    int size = cellSize(pitch);
    auto put = [&](int c, int r) { fill(x + c * pitch, y + r * pitch, x + c * pitch + size, y + r * pitch + size, BLACK); };
    for (char ch : str) {
        if (ch == '-') {
            for (int c = 0; c < 3; c++) put(c, 3);
        } else if (ch == 'o') {
            for (int i = 0; i < 9; i++) if (i != 4) put(i % 3, i / 3);
        } else {
            const uint8_t *rows = ch == '%' ? PERCENT : DIGITS[ch - '0'];
            for (int i = 0; i < 35; i++) if (rows[i / 5] >> (4 - i % 5) & 1) put(i % 5, i / 5);
        }
        x += (ch == '-' || ch == 'o' ? 4 : 6) * pitch;
    }
}

static bool dot(Minutes at, bool hours12, int column, int row) {
    if (column == 12) return row == 2 || row == 4;                  // the colon
    int place = column < 12 ? column / 6 : 2 + (column - 14) / 6;
    int x = column < 12 ? column % 6 : (column - 14) % 6;
    if (column == 13 || x == 5) return false;
    int hour = hours12 ? hour12(at) : at % DAY / 60, minute = at % 60;
    if (hours12 && place == 0 && hour < 10) return false;           // 4:05, not 04:05
    int digit = place == 0 ? hour / 10 : place == 1 ? hour % 10 : place == 2 ? minute / 10 : minute % 10;
    return DIGITS[digit][row] >> (4 - x) & 1;
}

Clock Screen::clock(int pitch) {
    int size = cellSize(pitch);
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            int x = M + c * pitch, y = M + r * pitch;
            if (dot(now, s.options.hours12, c, r)) fill(x, y, x + size, y + size, BLACK);
        }
    }
    return {M, M, pitch, s.options.hours12};
}

bool Screen::clockDots(uint8_t *image, const Clock &clock, Minutes shown, Minutes other) {
    int size = cellSize(clock.pitch), stride = clock.width() / 2;
    memset(image, 0xFF, stride * clock.height());
    bool any = false;
    for (int c = 0; c < 25; c++) {
        for (int r = 0; r < 7; r++) {
            if (!dot(shown, clock.hours12, c, r) || dot(other, clock.hours12, c, r)) continue;
            int x = c * clock.pitch, y = r * clock.pitch;
            fillImage(image, stride, x, y, x + size, y + size, BLACK);
            any = true;
        }
    }
    return any;
}

// --- blocks of the main page: only what has something to say ------------------

// When an event ends: a time, or the weekday if that is more than a day later.
std::string Screen::endText(const Event &e) const {
    return e.end - e.start <= DAY ? shortClock(e.end) : shortWeekday(e.end);
}

// Rows of events from `y` down. Returns the baseline of the last row, or -1 if
// not all of them fit; then the last row says how many are left.
// A wide column has the end of an event beside its start. In a narrow one it
// takes a second line, as a long title does: with `roomy` for every event,
// without it only for the current one, to tell why that is black.
int Screen::eventRows(int y, int bottom, Span c, const Events &events, bool roomy, bool live, bool paint) {
    const int step = 40, line = 32;
    const bool wide = c.x1 - c.x0 > 400;
    const int times = !wide ? 92 : s.options.hours12 ? 190 : 172, width = c.x1 - c.x0 - times - 4;
    for (size_t i = 0; i < events.size(); i++) {
        const Event &e = *events[i];
        bool now_ = live && !e.allDay && e.start <= now && now < e.end;
        bool ends = !e.allDay && e.end > e.start;
        std::string a = e.title, b;
        bool second = (roomy || (now_ && !wide)) && (twoLines(e.title, medium26, width, a, b) || (ends && !wide));
        bool last = i + 1 == events.size();
        if (y + step + second * line + (last ? 0 : step) > bottom) {
            // One more row may still fit if it is the last.
            if (paint) text(c.x0, y + step, format(t(MORE), (int)(events.size() - i)), medium24, GRAY);
            return -1;
        }
        y += step;
        int below = y + second * line;
        if (paint) {
            int ink = now_ ? WHITE : BLACK, soft = now_ ? WHITE : GRAY;
            if (now_) fill(c.x0 - 8, y - 29, c.x1 + 1, below + 10, BLACK);
            int w = text(c.x0, y, e.allDay ? t(ALL_DAY) : shortClock(e.start), e.allDay ? medium24 : bold26, ink);
            if (ends && wide) text(c.x0 + w, y, "–" + endText(e), medium24, soft);
            if (ends && !wide && second) text(c.x0, below, endText(e), medium24, soft);
            text(c.x0 + times, y, a, medium26, ink, false, width);
            text(c.x0 + times, below, b, medium26, ink, false, width);
        }
        y = below;
    }
    return y;
}

// The more room the other blocks leave, the more of it the calendar uses.
int Screen::calendar(int y, int bottom, Span c) {
    Events days[] = {eventsOn(now), eventsOn(now + DAY)};
    const int head = 40, day = 52;
    bool both = !days[0].empty() && !days[1].empty();

    if (!both || c.x1 - c.x0 > COLUMN) {
        int width = both ? (c.x1 - c.x0 - GAP) / 2 : c.x1 - c.x0, x = c.x0;
        for (int d = 0; d < 2; d++) {
            if (days[d].empty()) continue;
            Span part{x, x + width};
            heading(y + head, part, d ? ICON_TOMORROW : ICON_TODAY, t(d ? TOMORROW : TODAY));
            bool roomy = eventRows(y + head, bottom, part, days[d], true, true, false) >= 0;
            eventRows(y + head, bottom, part, days[d], roomy, true, true);
            x += width + GAP;
        }
        return bottom;
    }

    // Both days in one column: second lines only if everything fits.
    int first = y + head;
    int end = eventRows(first, bottom, c, days[0], true, true, false);
    bool roomy = end >= 0 && eventRows(end + day, bottom, c, days[1], true, true, false) >= 0;
    if (!roomy) end = eventRows(first, bottom, c, days[0], false, true, false);
    // Tomorrow needs room for its heading and an event, not only for "+N more".
    bool fits = end >= 0 && end + day + 40 * std::min((int)days[1].size(), 2) <= bottom;
    heading(first, c, ICON_TODAY, t(TODAY), fits ? "" : format(t(ALSO_TOMORROW), (int)days[1].size()));
    eventRows(first, bottom, c, days[0], roomy, true, true);
    if (!fits) return bottom;
    heading(end + day, c, ICON_TOMORROW, t(TOMORROW));
    eventRows(end + day, bottom, c, days[1], roomy, true, true);
    return bottom;
}

int Screen::printer(int y, int bottom, Span c) {
    const Printer &p = s.printer;
    if (p.status == Printer::FINISHED || p.status == Printer::FAILED) {
        heading(y + 40, c, ICON_PRINTER, t(PRINTER));
        text(c.x0, y + 80, t(p.status == Printer::FAILED ? FAILED : FINISHED), bold26);
        text(c.x0, y + 120, p.job, medium26, BLACK, false, c.x1 - c.x0);
        return y + 130;
    }
    std::string note = p.status == Printer::PAUSED ? t(PAUSED)
                     : p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str());
    heading(y + 40, c, ICON_PRINTER, t(PRINTER), note, p.status == Printer::PAUSED);
    int w = text(c.x1, y + 80, format("%d%%", p.percent), bold26, BLACK, true);
    text(c.x0, y + 80, p.job.empty() ? t(PRINTER) : p.job, medium26, BLACK, false, c.x1 - c.x0 - w - 16);
    bar(c.x0, y + 96, c.x1, p.percent);
    return y + 112;
}

int Screen::limits(int y, int bottom, Span c) {
    const Limit *both[] = {&s.session, &s.week};
    bool wide = c.x1 - c.x0 > COLUMN;
    int half = (c.x1 - c.x0 - GAP) / 2;
    // The 5 hours end within a day: the time alone is clear, and with a weekday it would not fit.
    std::string resets[2];
    for (int i = 0; i < 2; i++) {
        Minutes at = both[i]->resetsAt;
        if (at != NEVER) resets[i] = format(t(RESETS), (i ? when(at) : clockText(at)).c_str());
    }
    heading(y + 40, c, ICON_TERMINAL, "Claude", wide ? "" : resets[0]);
    for (int i = 0; i < 2; i++) {
        int x0 = wide ? c.x0 + i * (half + GAP) : c.x0, x1 = wide ? x0 + half : c.x1;
        int at = y + 80 + (wide ? 0 : i * 64);
        text(x0, at, t(i ? WEEK : SESSION), medium26);
        text(x1, at, format("%d%%", both[i]->percent), bold26, BLACK, true);
        bar(x0, at + 14, x1, both[i]->percent);
        if (wide && at + 66 <= bottom) text(x0, at + 66, resets[i], medium24, GRAY, false, half);
    }
    return y + (wide ? 150 : 174);
}

// A row per mailbox, or only the sum if there is no room for all.
int Screen::mail(int y, int bottom, Span c) {
    std::vector<Mail> boxes = newMail();
    int step = 40, rows = boxes.size();
    if (y + 40 + step * rows > bottom) step = 36;
    if (y + 40 + step * rows > bottom) rows = 0;
    heading(y + 40, c, ICON_MAIL, t(MAIL));
    if (!rows) {
        int sum = 0;
        bool silent = false;
        for (const Mailbox &m : mailboxes()) (m.unread < 0 ? silent = true : sum += m.unread);
        text(c.x1, y + 40, sum ? format("%d", sum) : silent ? "–" : "0", bold26, BLACK, true);
    }
    for (int i = 0; i < rows; i++) {
        int at = y + 40 + step * (i + 1), w = text(c.x1, at, boxes[i].count, bold26, BLACK, true);
        text(c.x0, at, boxes[i].name, medium26, BLACK, false, c.x1 - c.x0 - w - 12);
    }
    return y + 50 + step * rows;
}

std::vector<Mailbox> Screen::mailboxes() const {
    std::vector<Mailbox> all = s.ownMail;
    all.insert(all.end(), s.mail.begin(), s.mail.end());
    return all;
}

std::vector<Screen::Mail> Screen::newMail() const {
    std::vector<Mail> out;
    for (const Mailbox &m : mailboxes()) {
        if (m.unread) out.push_back({m.name, m.unread < 0 ? "–" : m.unread < 1000 ? format("%d", m.unread) : "999+"});
    }
    return out;
}

// Who wrote and about what. Only the mailboxes that the board reads itself.
void Screen::mailPage() {
    int sum = 0;
    for (const Mailbox &m : mailboxes()) sum += std::max(m.unread, 0);
    title(ICON_MAIL, t(MAIL), format(t(UNREAD), sum));
    const int x = M + (s.options.hours12 ? 124 : 90);
    int y = 148;
    for (const Letter &letter : s.letters) {
        if (y > 460) break;
        // The time for today, then the weekday, then the date.
        const Minutes age = now / DAY - letter.at / DAY;
        text(M, y, age < 1 ? clockText(letter.at) : age < 7 ? shortWeekday(letter.at) : format("%d.%02d", dateOf(letter.at).day, dateOf(letter.at).month), medium26, GRAY);
        int w = text(W - M, y, letter.mailbox, medium24, GRAY, true, 260);
        text(x, y, letter.from, bold26, BLACK, false, W - M - x - w - 24);
        const bool empty = letter.subject.empty();
        text(x, y + 30, empty ? t(NO_SUBJECT) : letter.subject, medium26, empty ? GRAY : BLACK, false, W - M - x);
        y += 76;
    }
}

// --- weather -----------------------------------------------------------------

static std::string degrees(int value) { return format(value < 0 ? "−%d°" : "%d°", abs(value)); }

// For number().
static std::string bigDegrees(int value) { return format("%do", value); }

// Now, under the date.
void Screen::weatherNow(int x, int y) {
    const Weather::Hour &h = *s.weather.hour(now);
    const Weather::Day &d = *s.weather.day(now);
    icon(x, y, iconOf(h.code, h.light), 6);
    number(x + 88, y - 2, bigDegrees(h.degrees), 6);
    text(x + 88, y + 70, degrees(d.low) + " … " + degrees(d.high), medium24, GRAY);
}

// The next hours, and below them the next days, as many as the width takes.
int Screen::forecast(int y, int bottom, Span c) {
    const Weather &w = s.weather;
    auto centered = [this](int middle, int base, const std::string &str, const Font &font, int level) {
        text(middle - textWidth(str, font) / 2, base, str, font, level);
    };
    int width = c.x1 - c.x0, n = std::max(width / 110, 1);
    for (int i = 0; i < n; i++) {
        Minutes at = (now / 60 + 1 + i * 2) * 60;
        const Weather::Hour *h = w.hour(at);
        if (!h) break;
        int middle = c.x0 + width * (2 * i + 1) / (2 * n);
        std::string label = s.options.hours12 ? format("%d %s", hour12(at), half(at)) : format("%02d", at % DAY / 60);
        centered(middle, y + 40, label, medium24, GRAY);
        icon(middle - 18, y + 54, iconOf(h->code, h->light), 3);
        centered(middle, y + 120, degrees(h->degrees), bold26, BLACK);
    }
    if (y + 242 > bottom) return y + 130;

    fill(c.x0, y + 139, c.x1 + 1, y + 140, LIGHT);
    n = std::max((width + 20) / 180, 1);
    for (int i = 0; i < n; i++) {
        const Weather::Day *d = w.day(now + (i + 1) * DAY);
        if (!d) break;
        int x = c.x0 + (width + 20) * i / n, end = c.x0 + (width + 20) * (i + 1) / n - 36;
        if (i) fill(x - 18, y + 156, x - 16, y + 244, LIGHT);
        text(x, y + 176, shortWeekday(now + (i + 1) * DAY), bold26);
        if (d->rain >= 20) text(end, y + 176, format("%d%%", d->rain), medium24, GRAY, true);
        icon(x, y + 192, iconOf(d->code, true), 4);
        text(x + 66, y + 212, degrees(d->high), bold26);
        text(x + 66, y + 242, degrees(d->low), medium24, GRAY);
    }
    return y + 244;
}

// --- agenda ----------------------------------------------------------------

// What is left of a day: whole-day events first, then by time.
Screen::Events Screen::eventsOn(Minutes at) const {
    Minutes day = at / DAY * DAY;
    Events out;
    for (const Event &e : s.calendar) {
        bool shown = e.allDay ? e.start <= day && day < e.end : e.start / DAY * DAY == day && e.end > now;
        if (shown) out.push_back(&e);
    }
    std::stable_sort(out.begin(), out.end(), [](const Event *a, const Event *b) {
        return a->allDay != b->allDay ? a->allDay : a->start < b->start;
    });
    return out;
}

// --- toast and page dots ---------------------------------------------------

struct Screen::Item {
    Notice what;
    Icon icon;
    std::string title, text;
    Minutes at;
    bool read;
};

static constexpr int ITEMS = 4;                     // on one page

NoticeSet Screen::problems() const {
    NoticeSet out = 0;
    if (s.waiting) out |= bitOf(Notice::CLAUDE_WAITS);
    if (battery >= 0 && battery <= 20) out |= bitOf(Notice::LOW_BATTERY);
    if (!connected) out |= bitOf(Notice::ONLY_CLOCK);
    if (!problem.empty()) out |= bitOf(Notice::OLD_DATA);
    if (s.calendarError || s.printerError || s.mailError || s.claudeError) out |= bitOf(Notice::NO_ANSWER);
    if (!mailProblem.empty()) out |= bitOf(Notice::MAIL_FAILS);
    return out;
}

std::vector<Screen::Item> Screen::items() const {
    std::vector<Item> out;
    const NoticeSet all = problems() | notices.there;
    for (int i = 0; i < static_cast<int>(Notice::COUNT); i++) {
        const Notice what = static_cast<Notice>(i);
        if (!(all & bitOf(what))) continue;
        Item item{what, ICON_ALERT, "", "", NEVER, !!(notices.read & bitOf(what))};
        int value = 0;
        if (i >= Notices::FIRST && i < Notices::FIRST + Notices::EVENTS) {
            item.at = notices.at[i - Notices::FIRST];
            value = notices.value[i - Notices::FIRST];
        }
        const std::string version = value ? versionText(value) : t(A_NEW_ONE);
        switch (what) {
            case Notice::CLAUDE_WAITS:
                item.icon = ICON_TERMINAL;
                item.title = t(WAITING);
                item.text = s.waitingProject.empty() ? s.waitingMessage : s.waitingProject + ": " + s.waitingMessage;
                item.at = s.waitingSince;
                break;
            case Notice::LOW_BATTERY:
                item.title = format(t(BATTERY), battery);
                item.text = t(CHARGE);
                break;
            case Notice::OLD_DATA:
                item.title = t(NOT_UPDATED);
                item.text = problem;
                break;
            case Notice::NO_ANSWER: {
                item.title = t(NO_DATA);
                const std::pair<bool, const char *> sources[] = {
                    {s.calendarError, t(CALENDAR)}, {s.printerError, t(PRINTER)}, {s.mailError, t(MAIL)}, {s.claudeError, "Claude"}};
                for (const auto &source : sources) {
                    if (source.first) item.text += (item.text.empty() ? "" : ", ") + std::string(source.second);
                }
                break;
            }
            case Notice::MAIL_FAILS:
                item.title = t(NO_MAIL);
                item.text = mailProblem;
                break;
            case Notice::PRINT_FAILED:
            case Notice::PRINT_DONE: {
                const bool failed = what == Notice::PRINT_FAILED;
                item.icon = ICON_PRINTER;
                item.title = t(failed ? FAILED : FINISHED);
                if (s.printer.status == (failed ? Printer::FAILED : Printer::FINISHED)) item.text = s.printer.job;
                break;
            }
            case Notice::NOT_INSTALLED:
                item.title = t(NOT_INSTALLED);
                item.text = updateProblem;
                break;
            case Notice::WENT_BACK:
                item.title = t(OLD_IS_BACK);
                item.text = format(t(DID_NOT_WORK), version.c_str());
                break;
            case Notice::NEW_VERSION:
                item.icon = ICON_DOWNLOAD;
                item.title = format(t(IS_OUT), version.c_str());
                item.text = t(caseButtons ? CASE_INSTALL_IT : INSTALL_IT);
                break;
            case Notice::UPDATED:
                item.icon = ICON_DOWNLOAD;
                item.title = t(INSTALLED);
                item.text = format(t(WORKS), version.c_str());
                break;
            case Notice::MAIL_WORKS:
                item.icon = ICON_MAIL;
                item.title = t(MAIL_CONNECTED);
                item.text = format(t(UNREAD), value);
                break;
            default:
                item.title = t(ONLY_CLOCK);
                item.text = t(caseButtons ? CASE_ADD_SOURCES : ADD_SOURCES);
        }
        out.push_back(item);
    }
    return out;
}

bool Screen::hasUnread() const { return (problems() | notices.there) & ~notices.read; }

int Screen::parts() const { return (items().size() + ITEMS - 1) / ITEMS; }

NoticeSet Screen::onPart() const {
    const std::vector<Item> all = items();
    NoticeSet out = 0;
    for (size_t i = part * ITEMS; i < all.size() && i < (part + 1u) * ITEMS; i++) out |= bitOf(all[i].what);
    return out;
}

// The most urgent one that has not been read, and how many more there are.
Screen::Toast Screen::toast() const {
    Toast out;
    int more = 0;
    for (const Item &item : items()) {
        if (item.read) continue;
        if (out.title.empty()) out = {item.title, item.text, item.at == NEVER ? "" : when(item.at), item.icon};
        else more++;
    }
    if (more) out.time = format(t(MORE), more);
    return out;
}

// What has been read already is less bold.
void Screen::noticesPage() {
    const std::vector<Item> all = items();
    const size_t from = part * ITEMS, to = std::min(from + ITEMS, all.size());
    std::string count = std::to_string(all.size());
    if (all.size() > ITEMS) count = (from + 1 < to ? std::to_string(from + 1) + "–" : "") + std::to_string(to) + " / " + count;
    title(ICON_BELL, t(NOTICES), count);
    int y = 156;
    for (size_t i = from; i < to; i++, y += 92) {
        const Item &item = all[i];
        icon(M + 6, y - 22, item.icon, 3);
        const int w = item.at == NEVER ? 0 : text(W - M, y, when(item.at), medium26, GRAY, true) + 24;
        text(M + 66, y, item.title, item.read ? medium26 : bold26, BLACK, false, W - 2 * M - 66 - w);
        text(M + 66, y + 34, item.text, medium26, item.read ? GRAY : BLACK, false, W - 2 * M - 66);
    }
}

void Screen::drawToast(const Toast &toast) {
    const int x0 = TOAST.x, x1 = TOAST.x + TOAST.w, y = TOAST_Y + 37;
    fill(x0, TOAST_Y, x1, TOAST_Y + TOAST_H, WHITE);
    fill(x0 + 4, TOAST_Y, x1 - 4, TOAST_Y + TOAST_H, BLACK);
    fill(x0, TOAST_Y + 4, x1, TOAST_Y + TOAST_H - 4, BLACK);
    fill(x0 + 1, TOAST_Y + 1, x1 - 1, TOAST_Y + TOAST_H - 1, BLACK);
    icon(x0 + 16, TOAST_Y + 16, toast.icon, 2, WHITE);
    int x = x0 + 54, right = x1 - 20;
    x += text(x, y, toast.title, bold26, WHITE) + 16;
    if (!toast.time.empty()) right -= text(right, y, toast.time, medium26, WHITE, true) + 16;
    text(x, y, toast.text, medium26, WHITE, false, right - x);
}

// The line at the bottom: where we are, and what the board runs on.
void Screen::foot(Page current) {
    std::vector<Page> pages;
    for (int p = 0; p < PAGE_NOTICES; p++) {
        if (p == current || has((Page)p)) pages.push_back((Page)p);
    }
    const int size = 12, step = 24;
    int x = W / 2 - ((int)pages.size() * step - size) / 2, y = FOOT_Y - size / 2;
    // The notices are no page like the others: they come and go. A bell to the left, which moves nothing.
    if (has(PAGE_NOTICES)) {
        static const char *const BELL[2][8] = {
            {"...##...", "..#..#..", ".#....#.", ".#....#.", ".#....#.", "########", "........", "...##..."},
            {"...##...", "..####..", ".######.", ".######.", ".######.", "########", "........", "...##..."}};
        const int left = x - 28;                    // as far from the first square as the squares are from each other
        for (int r = 0; r < 8; r++) {
            for (int c = 0; c < 8; c++) {
                if (BELL[current == PAGE_NOTICES][r][c] == '#') fill(left + c * 2, FOOT_Y - 8 + r * 2, left + c * 2 + 2, FOOT_Y - 6 + r * 2, BLACK);
            }
        }
    }
    for (Page p : pages) {
        if (pages.size() < 2 && !has(PAGE_NOTICES)) break;
        if (p == current) fill(x, y, x + size, y + size, BLACK);
        else frameRect(x, y, x + size, y + size, 2);
        x += step;
    }

    if (battery < 0) {
        icon(W - M - 24, FOOT_Y - 12, ICON_PLUG, 2);
        return;
    }
    x = W - M - 38;
    frameRect(x, FOOT_Y - 8, x + 34, FOOT_Y + 8, 2);
    fill(x + 34, FOOT_Y - 4, x + 38, FOOT_Y + 4, BLACK);
    for (int i = 0; i < 4; i++) {
        if (battery > i * 25 + 5) fill(x + 4 + i * 7, FOOT_Y - 4, x + 9 + i * 7, FOOT_Y + 4, BLACK);
    }
    text(x - 10, FOOT_Y + 8, format("%d%%", battery), medium24, GRAY, true);
}

// --- pages -----------------------------------------------------------------

bool Screen::has(Page page) const {
    switch (page) {
        case PAGE_CALENDAR: return !eventsOn(now).empty() || !eventsOn(now + DAY).empty();
        case PAGE_PRINTER: return s.printer.status != Printer::NONE || !s.printer.ams.empty();
        case PAGE_MAIL: return !s.letters.empty();
        case PAGE_WEATHER: return s.weather.known(now);
        case PAGE_CLAUDE: return s.hasLimits || s.waiting;
        case PAGE_NOTICES: return problems() | notices.there;
        default: return page == PAGE_MAIN;
    }
}

Clock Screen::draw(Page page) {
    memset(px, 0xFF, FRAME_BYTES);
    foot(page);
    Clock none{0, 0, 0, false};
    switch (page) {
        case PAGE_CALENDAR: return calendarPage(), none;
        case PAGE_PRINTER: return printerPage(), none;
        case PAGE_MAIL: return mailPage(), none;
        case PAGE_WEATHER: return weatherPage(), none;
        case PAGE_CLAUDE: return claudePage(), none;
        case PAGE_NOTICES: return noticesPage(), none;
        default: return mainPage();
    }
}

// The clock is always there, the rest comes and goes.
Clock Screen::mainPage() {
    Toast note = toast();
    if (!note.title.empty()) drawToast(note);

    // The first column is the widest. The calendar takes it, or else the forecast.
    const bool weather = s.weather.known(now), hasMail = !newMail().empty();
    std::vector<Block> list;
    if (s.printer.status != Printer::NONE) list.push_back(&Screen::printer);
    if (s.hasLimits) list.push_back(&Screen::limits);
    bool first = has(PAGE_CALENDAR);
    if (first) list.insert(list.begin(), &Screen::calendar);
    else if (weather && list.size() < 2) list.insert(list.begin(), &Screen::forecast), first = true;
    // Mail goes under the last column, unless that is the first one.
    const bool under = hasMail && list.size() > first;
    if (hasMail && !under) list.push_back(&Screen::mail);

    if (list.empty()) {
        Clock face = clock(36);
        text(M, 346, weekday(now) + ", " + date(now), bold44);
        if (s.options.hours12) text(W - M, 346, half(now), bold44, BLACK, true);
        return face;
    }

    Clock face = clock(26);
    const Span side{M + 25 * 26 + 28, W - M};
    int room = side.x1 - side.x0;
    if (s.options.hours12) room -= text(side.x1, 56, half(now), medium26, BLACK, true) + 10;
    std::string day = weekday(now);
    if (textWidth(day, bold32) > room) day = shortWeekday(now);
    text(side.x0, 56, day, bold32);
    text(side.x0, 96, date(now), medium32, BLACK, false, side.x1 - side.x0);
    if (weather) weatherNow(side.x0, 136);

    const int top = 236, bottom = note.title.empty() ? 492 : TOAST_Y - 12;
    fill(M, top - 1, W - M + 1, top + 1, BLACK);
    // Three columns. With two blocks the first takes two of them, unless both are small.
    int n = list.size(), x = M;
    for (int i = 0; i < n; i++) {
        int width = n == 1 ? W - 2 * M : n == 3 ? COLUMN : !first ? (W - 2 * M - GAP) / 2 : i ? COLUMN : 2 * COLUMN + GAP;
        const Span span{x, x + width};
        if (i) fill(x - GAP / 2 - 1, top + 20, x - GAP / 2 + 1, bottom, LIGHT);
        int end = (this->*list[i])(top, bottom, span);
        // As low as it fits, so that a small change above does not move it.
        if (under && i == n - 1) {
            int rows = newMail().size(), height = 40 + 36 * rows;
            if (bottom - height - 4 < end) height = 40;
            if (bottom - height - 4 >= end - 8) mail(bottom - height - 4, bottom, span);
        }
        x += width + GAP;
    }
    return face;
}

// Both days side by side, with room for long titles.
void Screen::calendarPage() {
    const int middle = 16, y = 140;
    title(ICON_TODAY, t(CALENDAR), weekday(now) + ", " + date(now));
    fill(W / 2 - 1, 120, W / 2 + 1, 492, LIGHT);
    const Span columns[] = {{M, W / 2 - middle}, {W / 2 + middle, W - M}};
    for (int d = 0; d < 2; d++) {
        const Span c = columns[d];
        heading(y, c, d ? ICON_TOMORROW : ICON_TODAY, t(d ? TOMORROW : TODAY));
        Events events = eventsOn(now + d * DAY);
        if (events.empty()) text(c.x0, y + 44, t(NOTHING), medium26, GRAY);
        else eventRows(y + 4, 496, c, events, eventRows(y + 4, 496, c, events, true, !d, false) >= 0, !d, true);
    }
}

void Screen::weatherPage() {
    const Weather &w = s.weather;
    const Weather::Hour &h = *w.hour(now);
    const Weather::Day &d = *w.day(now);
    const char *sky = (s.options.russian ? SKY_RU : SKY_EN)[skyOf(h.code)];
    // Open-Meteo asks for this line: https://open-meteo.com/en/licence
    title(iconOf(h.code, h.light), sky, t(CREDIT));
    number(M, 122, bigDegrees(h.degrees), 12);

    // The sun, from right to left.
    int x = W - M;
    const std::pair<Icon, int> sun[] = {{ICON_SUNSET, d.sunset}, {ICON_SUNRISE, d.sunrise}};
    for (const auto &event : sun) {
        if (event.second < 0) continue;                                  // polar day or night
        x -= text(x, 204, clockText(event.second), bold26, BLACK, true) + 46;
        icon(x, 180, event.first, 3);
        x -= 24;
    }
    // What was measured belongs to the time of the forecast.
    if (now - w.at < 90 && now >= w.at) {
        const char *unit = w.fahrenheit ? "mph" : s.options.russian ? "м/с" : "m/s";
        std::string line = format(t(FEELS), degrees(w.feels).c_str()) + "    " + format(t(WIND), w.wind, unit);
        line += "    " + format(t(HUMIDITY), w.humidity);
        text(W - M, 148, line, medium26, GRAY, true);
    }
    text(x, 204, s.place, medium26, GRAY, true, x - M - 300);
    fill(M, 235, W - M + 1, 236, LIGHT);
    forecast(236, 492, {M, W - M});
}

// One spool; the one in use is white on black, like the current event.
void Screen::spool(int x0, int y0, int x1, int y1, const Slot &slot) {
    const bool big = y1 - y0 >= 90;
    const int ink = slot.active ? WHITE : BLACK, paper = slot.active ? BLACK : WHITE, soft = slot.active ? WHITE : GRAY;
    const int pad = big ? 14 : 9, size = big ? 48 : 26, middle = big ? y0 + pad + size / 2 : (y0 + y1) / 2;
    if (slot.active) fill(x0, y0, x1, y1, BLACK);
    else frameRect(x0, y0, x1, y1, 2);
    if (slot.type.empty()) {
        text(x0 + pad, middle + 9, big ? t(EMPTY) : "–", medium26, soft);
        return;
    }

    int x = x0 + pad, y = middle - size / 2;
    fill(x, y, x + size, y + size, ink);
    fill(x + 2, y + 2, x + size - 2, y + size - 2, paper);
    fill(x + 4, y + 4, x + size - 4, y + size - 4, s.options.dark ? WHITE - slot.shade : slot.shade);    // the real one on both
    x += size + (big ? 12 : 8);
    int room = x1 - x - 8;
    std::string left = slot.remain >= 0 ? format("%d%%", slot.remain) : "";
    if (!big) {
        if (room > 120 && !left.empty()) room -= text(x1 - pad, middle + 9, left, medium24, soft, true) + 8;
        text(x, middle + 9, slot.type, bold24, ink, false, room);
        return;
    }
    text(x, y0 + pad + 21, slot.type, bold26, ink, false, room);
    text(x, y0 + pad + 48, slot.color, medium24, soft, false, room);
    if (slot.grams >= 0) text(x0 + pad, y1 - pad - 28, format(t(GRAMS), slot.grams), bold26, ink);
    if (left.empty()) return;
    text(x1 - pad, y1 - pad - 28, left, medium24, soft, true);
    bar(x0 + pad, y1 - pad - 14, x1 - pad, slot.remain, 14, 10, slot.active);
}

// Units of any number and size: one gets big spools, more of them get a row each.
void Screen::spools(int top, int bottom) {
    const std::vector<Ams> &units = s.printer.ams;
    if (units.empty()) return;
    if (units.size() == 1 && units[0].slots.size() <= 4) {
        const Ams &unit = units[0];
        const int gap = 12, width = (W - 2 * M - 3 * gap) / 4;
        std::string air;
        if (unit.drying > 0) air = format(t(DRYING), unit.drying / 60, unit.drying % 60) + "    ";
        if (unit.humidity >= 0) air += format(t(HUMIDITY), unit.humidity) + "    ";
        if (unit.temperature >= 0) air += format("%d°", unit.temperature);
        text(M, top + 24, unit.name.empty() ? t(HOLDER) : unit.name, bold26);
        text(W - M, top + 24, air, medium24, GRAY, true);
        for (size_t i = 0; i < unit.slots.size(); i++) {
            int x = M + i * (width + gap);
            spool(x, top + 38, x + width, std::min(bottom, top + 188), unit.slots[i]);
        }
        return;
    }

    // A cabinet takes several rows. Units with one spool go last, two in a row.
    struct Row { const Ams *unit; size_t from, count; int x0, x1; };
    std::vector<Row> cells;
    std::vector<int> line;                          // of each cell
    const size_t most = 5;
    const int half = (W - 2 * M - 12) / 2;
    int lines = 0, singles = 0;
    for (const Ams &unit : units) {
        for (size_t from = 0; unit.slots.size() > 1 && from < unit.slots.size(); from += most) {
            cells.push_back({&unit, from, std::min(most, unit.slots.size() - from), M, W - M});
            line.push_back(lines++);
        }
    }
    for (const Ams &unit : units) {
        if (unit.slots.size() > 1) continue;
        int x = singles % 2 ? W - M - half : M;
        cells.push_back({&unit, 0, 1, x, x + half});
        line.push_back(lines + singles++ / 2);
    }
    lines += (singles + 1) / 2;

    // Rows get no lower than the text needs; what does not fit is left out.
    const int height = std::min(std::max((bottom - top) / lines, 40), 64), label = 220, gap = 8;
    for (size_t i = 0; i < cells.size(); i++) {
        const Row &r = cells[i];
        int y = top + line[i] * height, base = y + height / 2 + 5;
        if (y + height - gap > bottom) break;
        if (!r.from) {
            std::string humidity = r.unit->humidity >= 0 ? format("%d%%", r.unit->humidity) : "";
            int w = text(r.x0, base, r.unit->name.empty() ? t(HOLDER) : r.unit->name, bold24, BLACK, false, label - (humidity.empty() ? 12 : 72));
            text(r.x0 + w + 12, base, humidity, medium24, GRAY);
        }
        // The rows of a cabinet have cells of one width.
        int n = r.unit->slots.size() > most ? most : r.count, width = (r.x1 - r.x0 - label - (n - 1) * gap) / n;
        for (size_t k = 0; k < r.count; k++) {
            int x = r.x0 + label + k * (width + gap);
            spool(x, y, x + width, y + height - gap, r.unit->slots[r.from + k]);
        }
    }
}

void Screen::printerPage() {
    const Printer &p = s.printer;
    std::string heat;
    const std::pair<int, int> parts[] = {{NOZZLE, p.nozzle}, {BED, p.bed}, {CHAMBER, p.chamber}};
    for (const auto &part : parts) {
        if (part.second >= 0) heat += (heat.empty() ? "" : "    ") + format(t(part.first), part.second);
    }
    if (p.status != Printer::PRINTING && p.status != Printer::PAUSED) {
        bool idle = p.status == Printer::NONE;
        const char *status = t(idle ? NOT_PRINTING : p.status == Printer::FAILED ? FAILED : FINISHED);
        title(ICON_PRINTER, idle || p.job.empty() ? t(PRINTER) : p.job, status, !idle);
        text(M, 148, heat, medium26, GRAY);
        spools(190, 496);
        return;
    }
    std::string note = p.status == Printer::PAUSED ? t(PAUSED)
                     : p.doneAt == NEVER ? t(PREPARING) : format(t(DONE_AT), when(p.doneAt).c_str());
    title(ICON_PRINTER, p.job.empty() ? t(PRINTER) : p.job, note, p.status == Printer::PAUSED);
    number(M, 122, format("%d%%", p.percent), 12);
    if (p.layer && p.layers) text(W - M, 148, format(t(LAYER), p.layer, p.layers), medium26, BLACK, true);
    text(W - M, 204, heat, medium26, GRAY, true);
    bar(M, 228, W - M, p.percent, 24, 40);
    spools(p.ams.size() == 1 ? 284 : 276, 500);
}

void Screen::claudePage() {
    title(ICON_TERMINAL, "Claude");
    if (s.hasLimits) {
        const Limit *both[] = {&s.session, &s.week};
        for (int i = 0; i < 2; i++) {
            int y = 122 + i * 160;
            number(M, y, format("%d%%", both[i]->percent), 12);
            text(W - M, y + 26, t(i ? WEEK : SESSION), medium26, BLACK, true);
            if (both[i]->resetsAt != NEVER) {
                text(W - M, y + 82, format(t(RESETS), when(both[i]->resetsAt).c_str()), medium26, GRAY, true);
            }
            bar(M, y + 104, W - M, both[i]->percent, 24, 40);
        }
    }
    if (s.waiting) {                                // the most urgent of all
        const Item first = items()[0];
        drawToast({first.title, first.text, first.at == NEVER ? "" : when(first.at), first.icon});
    }
}

void Screen::drawMessage(Icon what, const std::string &name, const std::string &str) {
    memset(px, 0xFF, FRAME_BYTES);
    title(what, name);
    int y = 168;
    for (size_t from = 0, end; from <= str.size(); from = end + 1, y += 48) {
        end = std::min(str.find('\n', from), str.size());
        text(M, y, str.substr(from, end - from), medium32, BLACK, false, W - 2 * M);
    }
}

void Screen::drawInstall(const std::string &version, int percent, unsigned mood) {
    memset(px, 0xFF, FRAME_BYTES);
    title(ICON_DOWNLOAD, format(t(INSTALLING), version.c_str()));
    number(M, 156, std::to_string(percent) + "%", 18);
    bar(M, 318, W - M, percent, 28, 30);
    const char *remark = percent >= 100 ? t(CHECKING) : (s.options.russian ? MOODS_RU : MOODS_EN)[mood % MOODS];
    text(M, 404, std::string(remark) + "…", medium32);
    text(M, 508, t(KEEP_CABLE), medium24, GRAY, false, W - 2 * M);
}

void Screen::Menu::move(int step) {
    do selected = (Choice)((selected + CHOICE_COUNT + step) % CHOICE_COUNT);
    while (selected == INSTALL && newVersion.empty());
}

void Screen::drawMenu(const Menu &menu) {
    memset(px, 0xFF, FRAME_BYTES);
    title(ICON_GEAR, t(MENU), format(t(VERSION_NOW), menu.version.c_str()));
    const Options &o = s.options;
    const struct { Icon icon; std::string name, value; } rows[CHOICE_COUNT] = {
        {ICON_DOWNLOAD, format(t(INSTALL_NOW), menu.newVersion.c_str()), ""},
        {ICON_REFRESH, t(GET_DATA), menu.busy ? t(UPDATING) : menu.fetchedAt == NEVER ? "" : format(t(UPDATED_AT), shortClock(menu.fetchedAt).c_str())},
        {ICON_WIFI, t(SETTINGS), t(ON_PHONE)},
        {ICON_CONTRAST, t(COLORS), t(o.dark ? DARK_COLORS : LIGHT_COLORS)},
        {ICON_MOON, t(NIGHT_PAUSE), o.night ? shortClock(o.nightStart) + "–" + shortClock(o.nightEnd) : t(OFF)},
        {ICON_GLOBE, t(SCREEN_LANGUAGE), t(THIS_LANGUAGE)},
        {ICON_TURN, t(UPSIDE_DOWN), t(menu.rotated ? ON : OFF)},
        {ICON_BACK, t(GO_BACK), ""},
    };
    constexpr int ROW = 46;
    int y = 114;
    for (int i = menu.newVersion.empty() ? REFRESH : INSTALL; i < CHOICE_COUNT; i++, y += ROW) {
        const bool on = i == menu.selected;
        if (on) fill(M, y, W - M, y + ROW, BLACK);
        icon(M + 16, y + 11, rows[i].icon, 2, on ? WHITE : BLACK);
        int w = text(W - M - 16, y + 32, rows[i].value, medium26, on ? WHITE : GRAY, true);
        text(M + 58, y + 32, rows[i].name, on ? bold26 : medium26, on ? WHITE : BLACK, false, W - 2 * M - 58 - w - 32);
    }
    if (caseButtons) {                              // above the buttons of the case
        icon(254 - 12, 505, ICON_UP, 2, GRAY);
        text(515 - textWidth(t(CHOOSE), medium24) / 2, 524, t(CHOOSE), medium24, GRAY);
        icon(775 - 12, 505, ICON_DOWN, 2, GRAY);
    } else {
        text(M, 524, t(PRESS), medium24, GRAY);
        text(W - M, 524, t(HOLD), medium24, GRAY, true);
    }
}

void Screen::drawSetup(const std::string &network, const std::string &password, const std::string &address,
                       int qrSize, const std::function<bool(int x, int y)> &qr) {
    memset(px, 0xFF, FRAME_BYTES);
    // Whole pixels per module, and the white border of 4 modules that scanners need.
    const int side = 420, module = side / (qrSize + 4), size = module * qrSize;
    const int left = W - 60 - size, top = (H - size) / 2;
    for (int y = 0; y < qrSize; y++) {
        for (int x = 0; x < qrSize; x++) {
            if (qr(x, y)) fill(left + x * module, top + y * module, left + (x + 1) * module, top + (y + 1) * module, BLACK);
        }
    }
    if (s.options.dark) {                           // scanners want black on white, with its border
        const int border = 4 * module;
        for (int y = top - border; y < top + size + border; y++) {
            for (int x = (left - border) / 2; x < (left + size + border) / 2; x++) px[y * W / 2 + x] ^= 0xFF;
        }
    }
    icon(M, 60, ICON_GEAR, 4);
    text(M + 66, 100, "Setup", bold44);
    text(M, 176, "1. Scan the code with a phone", medium26);
    text(M, 212, "and join the network", medium26);
    text(M, 268, "2. The settings page opens", medium26);
    text(M, 304, "by itself", medium26);

    text(M, 386, "By hand", medium24, GRAY);
    const std::string lines[][2] = {{"Wi-Fi", network}, {"Password", password}, {"Page", address}};
    for (int i = 0; i < 3; i++) {
        text(M, 424 + i * 38, lines[i][0], medium26);
        text(M + 136, 424 + i * 38, lines[i][1], bold26);
    }
}
