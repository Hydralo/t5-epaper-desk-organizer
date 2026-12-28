#include "ui/screen.h"

#include <string.h>

#include <algorithm>

#include "core/version.h"
#include "ui/widgets/widget.h"

static constexpr size_t COLUMNS = 3;                // of the main page, at most

static const Text BATTERY = {"Battery %d%%", "Батарея %d%%"};
static const Text CHARGE = {"connect a charger", "подключи зарядку"};
static const Text OPEN_PASSWORDS = {"Passwords are not encrypted", "Пароли не зашифрованы"};
static const Text OLD_SCRIPT = {"Update claude_usage.sh", "Обновите claude_usage.sh"};
static const Text NEEDS_NEWER = {"The one on the computer is too old", "Скрипт на компьютере устарел"};
static const Text SEE_ABOUT = {"see About in the settings", "смотри About в настройках"};
static const Text NO_UPDATES = {"No updates", "Обновлений нет"};
static const Text IS_NEWEST = {"%s is the newest version", "%s самая новая"};
static const Text NOT_CHECKED = {"Update check failed", "Обновления не проверены"};
static const Text GITHUB_SILENT = {"GitHub does not answer, try later", "GitHub не отвечает"};
static const Text NOT_UPDATED = {"Not updated", "Нет обновления"};
static const Text NO_DATA = {"No data", "Нет данных"};
static const Text ONLY_CLOCK = {"Only the clock", "Только часы"};
static const Text ADD_SOURCES = {"hold the button for 3 s and choose Settings", "держи кнопку 3 с и выбери «Настройки»"};
static const Text IS_OUT = {"Version %s", "Версия %s"};
static const Text INSTALL_IT = {"is out, hold the button for 3 s for the menu", "вышла, для меню держи кнопку 3 с"};
static const Text NOT_INSTALLED = {"Not installed", "Не установлено"};
static const Text OLD_IS_BACK = {"The old version is back", "Вернулась старая версия"};
static const Text DID_NOT_WORK = {"%s did not work", "%s не заработала"};
static const Text INSTALLED = {"Updated", "Обновлено"};
static const Text WORKS = {"version %s works", "версия %s работает"};
static const Text A_NEW_ONE = {"The new version", "Новая версия"};
static const Text MENU = {"Menu", "Меню"};
static const Text VERSION_NOW = {"version %s", "версия %s"};
static const Text INSTALL_NOW = {"Install version %s", "Установить версию %s"};
static const Text GET_DATA = {"Get new data now", "Обновить данные"};
static const Text UPDATED_AT = {"updated at %s", "обновлено в %s"};
static const Text UPDATING = {"updating…", "обновляю…"};
static const Text SETTINGS = {"Settings", "Настройки"};
static const Text ON_PHONE = {"on a phone or a computer", "с телефона или компьютера"};
static const Text COLORS = {"Colors", "Цвета"};
static const Text LIGHT_COLORS = {"black on white", "чёрным по белому"};
static const Text DARK_COLORS = {"white on black", "белым по чёрному"};
static const Text NIGHT_PAUSE = {"No updates at night", "Ночью не обновлять"};
static const Text OFF = {"off", "выкл"};
static const Text ON = {"on", "вкл"};
static const Text SCREEN_LANGUAGE = {"Language", "Язык"};
static const Text THIS_LANGUAGE = {"English", "Русский"};
static const Text UPSIDE_DOWN = {"Upside down", "Вверх ногами"};
static const Text TURN_IT_OFF = {"Turn off", "Выключить"};
static const Text TURNED_OFF = {"Turned off", "Выключено"};
static const Text TURN_ON = {"Press the button to turn it on.", "Нажми кнопку, чтобы включить."};
static const Text CASE_TURN_ON = {"Press any button to turn it on.", "Нажми любую кнопку, чтобы включить."};
static const Text GO_BACK = {"Back", "Назад"};
static const Text PRESS = {"Press: next", "Нажать: дальше"};
static const Text HOLD = {"Hold: choose", "Держать: выбрать"};
static const Text INSTALLING = {"Installing %s", "Установка %s"};
static const Text KEEP_CABLE = {"Leave the cable in if there is one. The board restarts by itself.", "Кабель, если он подключён, не вынимай. Плата перезапустится сама."};
static const Text CHECKING = {"Checking every single byte", "Проверяю каждый байт"};
static const Text CASE_ADD_SOURCES = {"add more in the settings", "добавь ещё в настройках"};
static const Text CASE_INSTALL_IT = {"is out, install it from the menu", "вышла, установи её из меню"};
static const Text PAUSED_UNTIL = {"paused until %s", "пауза до %s"};
static const Text STARTING = {"Starting %s", "Запуск %s"};
static const Text CONNECTING = {"Connecting", "Подключение"};
static const Text IS_INSTALLED = {"Installed", "Установлено"};
static const Text JOINING = {"Joining the Wi-Fi", "Подключение к Wi-Fi"};
static const Text JOINED = {"Joined the Wi-Fi", "Wi-Fi подключён"};
static const Text GETTING = {"Getting new data", "Загрузка данных"};
static const Text GET_LATER = {"Get new data", "Загрузить данные"};
static const Text READY = {"Ready", "Готово"};
static const Text TRYING = {"trying for %d more min", "попытки ещё %d мин"};
static const Text TRY_LATER = {"next try in 10 minutes", "следующая попытка через 10 минут"};
static const Text OR_BACK = {"Leave the board on. If this fails, the old version comes back by itself.", "Не выключай плату. Если не получится, старая версия вернётся сама."};
static const Text OR_SETUP = {"For the settings hold the button for 3 s.", "Для настроек зажми кнопку на 3 с."};
static const Text OR_BOTH = {"For the settings hold the button for 3 s. Otherwise the old version comes back.", "Для настроек зажми кнопку на 3 с. Иначе вернётся старая версия."};
static const Text NOTICES = {"Notifications", "Уведомления"};
static const Text CHOOSE = {"choose", "выбрать"};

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

// In the order of Page, without the first and the last one.
const Widget *const WIDGETS[WIDGET_COUNT] = {&CALENDAR_WIDGET, &PRINTER_WIDGET, &MAIL_WIDGET, &WEATHER_WIDGET, &CLAUDE_WIDGET};

// Widths in sixths of the page. setup_page.h draws them and names the places.
const Layout LAYOUT[LAYOUTS] = {
    {"wide-halves", {{0, 4}, {1, 2}, {1, 2}}},
    {"halves-wide", {{0, 2}, {0, 2}, {1, 4}}},
    {"three", {{0, 2}, {1, 2}, {2, 2}}},
    {"wide-one", {{0, 4}, {1, 2}}},
    {"whole", {{0, 6}}},
};

// --- notices ---------------------------------------------------------------

struct Screen::Item : Told {
    Notice what;
    bool read;
    Page page = PAGE_NOTICES;                       // of the widget it is from, if there is one
};

static constexpr int ITEMS = 4;                     // on one page

NoticeSet Screen::problems() const {
    NoticeSet out = 0;
    if (battery >= 0 && battery <= 20) out |= bitOf(Notice::LOW_BATTERY);
    if (!connected) out |= bitOf(Notice::ONLY_CLOCK);
    if (!problem.empty()) out |= bitOf(Notice::OLD_DATA);
    if (notEncrypted) out |= bitOf(Notice::NOT_ENCRYPTED);
    if (oldScript) out |= bitOf(Notice::OLD_SCRIPT);
    for (const Widget *w : WIDGETS) {
        if (w->silent && s.*w->silent) out |= bitOf(Notice::NO_ANSWER);
        if (w->problems) out |= w->problems(*this);
    }
    return out;
}

// What no widget tells.
void Screen::tell(Notice what, int value, Told &out) const {
    const std::string version = value ? versionText(value) : t(A_NEW_ONE);
    switch (what) {
        case Notice::LOW_BATTERY:
            out.title = format(t(BATTERY), battery);
            out.text = t(CHARGE);
            break;
        case Notice::OLD_DATA:
            out.title = t(NOT_UPDATED);
            out.text = problem;
            break;
        case Notice::NO_ANSWER:
            out.title = t(NO_DATA);
            for (const Widget *w : WIDGETS) {
                if (w->silent && s.*w->silent) out.text += (out.text.empty() ? "" : ", ") + std::string(t(w->name));
            }
            break;
        case Notice::NOT_ENCRYPTED:
            out.title = t(OPEN_PASSWORDS);
            out.text = t(SEE_ABOUT);
            break;
        case Notice::OLD_SCRIPT:
            out.title = t(OLD_SCRIPT);
            out.text = t(NEEDS_NEWER);
            break;
        case Notice::NOT_INSTALLED:
            out.title = t(NOT_INSTALLED);
            out.text = updateProblem;
            break;
        case Notice::WENT_BACK:
            out.title = t(OLD_IS_BACK);
            out.text = format(t(DID_NOT_WORK), version.c_str());
            break;
        case Notice::NEW_VERSION:
            out.icon = ICON_DOWNLOAD;
            out.title = format(t(IS_OUT), version.c_str());
            out.text = t(caseButtons ? CASE_INSTALL_IT : INSTALL_IT);
            break;
        case Notice::UPDATED:
            out.icon = ICON_DOWNLOAD;
            out.title = t(INSTALLED);
            out.text = format(t(WORKS), version.c_str());
            break;
        case Notice::CHECKED:                       // the version that is there already, 0: no answer
            if (value) out.icon = ICON_DOWNLOAD;
            out.title = t(value ? NO_UPDATES : NOT_CHECKED);
            out.text = value ? format(t(IS_NEWEST), version.c_str()) : t(GITHUB_SILENT);
            break;
        case Notice::ONLY_CLOCK:
            out.title = t(ONLY_CLOCK);
            out.text = t(caseButtons ? CASE_ADD_SOURCES : ADD_SOURCES);
            break;
        default: break;                             // there is none, see tools/test.cpp
    }
}

std::vector<Screen::Item> Screen::items() const {
    std::vector<Item> out;
    const NoticeSet all = problems() | notices.there;
    for (int i = 0; i < static_cast<int>(Notice::COUNT); i++) {
        Item item;
        item.what = static_cast<Notice>(i);
        if (!(all & bitOf(item.what))) continue;
        item.read = notices.read & bitOf(item.what);
        int value = 0;
        if (i >= Notices::FIRST && i < Notices::FIRST + Notices::EVENTS) {
            item.at = notices.at[i - Notices::FIRST];
            value = notices.value[i - Notices::FIRST];
        }
        for (int w = 0; w < WIDGET_COUNT && item.page == PAGE_NOTICES; w++) {
            if (WIDGETS[w]->tell && WIDGETS[w]->tell(*this, item.what, value, item)) item.page = static_cast<Page>(w + 1);
        }
        if (item.page == PAGE_NOTICES) tell(item.what, value, item);
        out.push_back(item);
    }
    return out;
}

// No page tells again below what it is about. The list of notices is about all of them.
std::vector<Screen::Item> Screen::unread(Page page) const {
    std::vector<Item> out;
    if (page == PAGE_NOTICES) return out;
    for (const Item &item : items()) if (!item.read && item.page != page) out.push_back(item);
    return out;
}

bool Screen::hasUnread(Page page) const { return !unread(page).empty(); }

NoticeSet Screen::toldBy(Page page) const {
    NoticeSet out = 0;
    for (const Item &item : items()) if (item.page == page && page != PAGE_NOTICES) out |= bitOf(item.what);
    return out;
}

int Screen::parts() const { return (items().size() + ITEMS - 1) / ITEMS; }

NoticeSet Screen::onPart() const {
    const std::vector<Item> all = items();
    NoticeSet out = 0;
    for (size_t i = part * ITEMS; i < all.size() && i < (part + 1u) * ITEMS; i++) out |= bitOf(all[i].what);
    return out;
}

// The most urgent one that has not been read, and how many more there are. Lies
// on top of whatever page there is, which does not have to know about it.
void Screen::unreadBar(Page page) {
    const std::vector<Item> all = unread(page);
    if (all.empty()) return;
    drawToast(all[0], all.size() > 1 ? format(t(MORE), static_cast<int>(all.size() - 1)) : all[0].at == NEVER ? "" : when(all[0].at));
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
// The line at the bottom: where we are, and what the board runs on.
// The system line: which mode, which page, which power. Nothing else, see
// docs/design.md.
void Screen::foot(Page current) {
    if (asleep) {
        icon(M, FOOT_Y - 12, ICON_MOON, 2);
        text(M + 34, FOOT_Y + 8, format(t(PAUSED_UNTIL), shortClock(options.nightEnd).c_str()), medium24, GRAY);
    }
    std::vector<Page> pages;
    for (Page p : order()) if (p != PAGE_NOTICES && (p == current || has(p))) pages.push_back(p);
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
    if (page == PAGE_MAIN) return true;
    if (page == PAGE_NOTICES) return problems() | notices.there;
    return WIDGETS[page - 1]->hasPage(*this);
}

// The main page is always the first one, and the notices are the last, so to the left of it.
std::vector<Page> Screen::order() const {
    std::vector<Page> out = {PAGE_MAIN};
    auto add = [&](int widget) {
        const Page page = static_cast<Page>(widget + 1);
        if (std::find(out.begin(), out.end(), page) == out.end()) out.push_back(page);
    };
    for (size_t from = 0, to; from < options.pages.size(); from = to + 1) {
        to = std::min(options.pages.find(' ', from), options.pages.size());
        const std::string key = options.pages.substr(from, to - from);
        for (int i = 0; i < WIDGET_COUNT; i++) if (key == WIDGETS[i]->key) add(i);
    }
    for (int i = 0; i < WIDGET_COUNT; i++) add(i);
    out.push_back(PAGE_NOTICES);
    return out;
}

Clock Screen::draw(Page page) {
    memset(px, 0xFF, FRAME_BYTES);
    foot(page);
    floor = SYSTEM_LINE;
    face.pitch = TITLE_CLOCK;
    if (page == PAGE_MAIN) face = mainPage();
    else if (page == PAGE_NOTICES) noticesPage();
    else WIDGETS[page - 1]->page(*this);
    floor = H;
    unreadBar(page);
    return face;
}

// Each column begins with a third of the page, or two for a place that is wide.
// Only a widget that has more to say there gets more: the nearest one takes the
// room that is left. If there is none, it stays empty and nobody moves.
void Screen::spread(std::vector<Column> &list) const {
    auto spreads = [this](const Column &c) {
        return std::any_of(c.stack.begin(), c.stack.end(), [this](const Widget *w) { return w->spreads && w->spreads(*this); });
    };
    if (std::none_of(list.begin(), list.end(), spreads)) {
        list.erase(std::remove_if(list.begin(), list.end(), [](const Column &c) { return c.stack.empty(); }), list.end());
        for (Column &c : list) c.width = 2;
        return;
    }
    const int n = list.size();
    std::vector<int> width(n);
    for (int i = 0; i < n; i++) {
        const int needs = list[i].stack.empty() ? 0 : spreads(list[i]) ? list[i].width : 2;
        width[i] += needs;
        int to = i;
        for (int away = 1; !spreads(list[to]); away++) {        // to the left first
            for (int j : {i + away, i - away}) if (j >= 0 && j < n && spreads(list[j])) to = j;
        }
        width[to] += list[i].width - needs;
    }
    std::vector<Column> out;
    int at = 0;
    for (int i = 0; i < n; i++) {
        if (list[i].stack.empty()) continue;
        out.push_back({width[i], list[i].stack, at});
        at += width[i];
    }
    list = out;
}

// The owner has not chosen: whoever has something to show.
std::vector<Screen::Column> Screen::freeColumns() const {
    std::vector<const Widget *> list;
    const Widget *first = nullptr, *under = nullptr;
    for (const Widget *w : WIDGETS) if (w->place == Widget::WIDE && !first && w->hasBlock(*this)) first = w;
    for (const Widget *w : WIDGETS) if (w->place == Widget::COLUMN && w->hasBlock(*this)) list.push_back(w);
    for (const Widget *w : WIDGETS) if (w->place == Widget::STAND_IN && !first && list.size() < COLUMNS && w->hasBlock(*this)) first = w;
    for (const Widget *w : WIDGETS) if (w->place == Widget::UNDER && w->hasBlock(*this)) under = w;
    if (first) list.insert(list.begin(), first);
    if (list.size() > COLUMNS) list.resize(COLUMNS);
    // Shares the last column if the first one is taken, or else there would be room left.
    const bool shares = under && (list.size() == COLUMNS || (first && list.size() > 1));
    if (under && !shares) list.push_back(under);

    std::vector<Column> out;
    for (int i = 0; i < (int)COLUMNS; i++) {
        out.push_back({2, {}, 2 * i});
        if (i < (int)list.size()) out.back().stack.push_back(list[i]);
    }
    if (shares) out[list.size() - 1].stack.push_back(under);
    if (first) {                                    // it comes first here as well
        out.resize(list.size());
        out[0].width = 2 * (COLUMNS - list.size() + 1);
    }
    spread(out);
    return out;
}

// Each widget in its place.
std::vector<Screen::Column> Screen::chosenColumns(const Layout &layout, const std::string &names) const {
    std::vector<Column> out;
    size_t from = 0;
    int at = 0;
    for (const auto &place : layout.places) {
        if (!place.width) continue;
        if (place.column == (int)out.size()) {
            out.push_back({place.width, {}, at});
            at += place.width;
        }
        from = std::min(names.find_first_not_of(' ', from), names.size());
        const size_t end = std::min(names.find(' ', from), names.size());
        for (const Widget *w : WIDGETS) {
            if (!names.compare(from, end - from, w->key) && w->hasBlock(*this)) out.back().stack.push_back(w);
        }
        from = end;
    }
    spread(out);
    return out;
}

// Nothing is asked for at night, so only who is still right in the morning.
std::vector<Screen::Column> Screen::nightColumns() const {
    std::vector<Column> out;
    for (const Widget *w : WIDGETS) if (w->untilMorning && w->hasBlock(*this) && out.size() < COLUMNS) out.push_back({2, {w}, 0});
    if (out.empty()) return out;
    out[0].width = 2 * (COLUMNS - out.size() + 1);
    for (size_t i = 1; i < out.size(); i++) out[i].at = out[i - 1].at + out[i - 1].width;
    return out;
}

std::vector<Screen::Column> Screen::columns() const {
    if (asleep) return nightColumns();
    const size_t end = std::min(options.main.find(' '), options.main.size());
    for (const Layout &layout : LAYOUT) {
        if (!options.main.compare(0, end, layout.key)) return chosenColumns(layout, options.main.substr(end));
    }
    return freeColumns();
}

// The clock is always there, the rest comes and goes.
Clock Screen::mainPage() {
    const std::vector<Column> list = columns();
    if (list.empty()) {
        Clock face = clock(36, M, M);
        text(M, 346, weekday(now) + ", " + date(now), bold44);
        if (options.hours12) text(W - M, 346, half(now), bold44, BLACK, true);
        return face;
    }

    Clock face = clock(26, M, M);
    const Span side{M + 25 * 26 + 28, W - M};
    int room = side.x1 - side.x0;
    if (options.hours12) room -= text(side.x1, 56, half(now), medium26, BLACK, true) + 10;
    std::string day = weekday(now);
    if (textWidth(day, bold32) > room) day = shortWeekday(now);
    text(side.x0, 56, day, bold32);
    text(side.x0, 96, date(now), medium32, BLACK, false, side.x1 - side.x0);
    for (const Widget *w : WIDGETS) if (w->corner && w->hasBlock(*this)) w->corner(*this, side.x0, 136);

    const int top = 236, bottom = 492;
    fill(M, top - 1, W - M + 1, top + 1, BLACK);
    for (const Column &c : list) {
        const int x = M + (W - 2 * M + GAP) * c.at / 6;
        const Span span{x, x + (W - 2 * M + GAP) * c.width / 6 - GAP};
        if (&c != &list.front()) fill(x - GAP / 2 - 1, top + 20, x - GAP / 2 + 1, bottom, LIGHT);
        const bool shared = c.stack.size() > 1;
        c.stack[0]->block(*this, top, shared ? top + HALF : bottom, span);
        if (shared) c.stack[1]->block(*this, top + HALF, bottom, span);
    }
    return face;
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

// Nothing that would grow old: no time, no charge.
void Screen::drawOff() { drawMessage(ICON_POWER, t(TURNED_OFF), t(caseButtons ? CASE_TURN_ON : TURN_ON)); }

void Screen::drawInstall(const std::string &version, int percent, unsigned mood) {
    memset(px, 0xFF, FRAME_BYTES);
    title(ICON_DOWNLOAD, format(t(INSTALLING), version.c_str()));
    number(M, 156, std::to_string(percent) + "%", 18);
    bar(M, 318, W - M, percent, 28, 30);
    const char *remark = percent >= 100 ? t(CHECKING) : (options.russian ? MOODS_RU : MOODS_EN)[mood % MOODS];
    text(M, 404, std::string(remark) + "…", medium32);
    text(M, 508, t(KEEP_CABLE), medium24, GRAY, false, W - 2 * M);
}

// The cells are those of the bar: black is done, gray is still to come.
void Screen::drawStart(const Start &start) {
    memset(px, 0xFF, FRAME_BYTES);
    const bool isNew = !start.version.empty(), fails = !start.problem.empty();
    title(isNew ? ICON_DOWNLOAD : ICON_WIFI, isNew ? format(t(STARTING), start.version.c_str()) : t(CONNECTING));
    enum { DONE, NOW, LATER };
    int y = 176;
    auto row = [&](int is, const std::string &name, const std::string &note) {
        constexpr int CELL = 28;
        fill(M, y - 24, M + CELL, y - 24 + CELL, is == LATER ? LIGHT : BLACK);
        if (is == NOW) fill(M + 4, y - 20, M + CELL - 4, y - 28 + CELL, WHITE);
        const int x = M + CELL + 24;
        const int w = text(x, y, name, is == NOW ? bold32 : medium32, is == LATER ? GRAY : BLACK);
        text(W - M, y, note, medium26, is == NOW ? BLACK : GRAY, true, W - M - x - w - 24);
        y += 68;
    };
    const std::string again = !fails ? "" : start.minutes ? format(t(TRYING), start.minutes) : t(TRY_LATER);
    if (isNew) row(DONE, t(IS_INSTALLED), "");
    row(start.joined ? DONE : NOW, t(start.joined ? JOINED : JOINING), start.joined || !fails ? start.network : again);
    row(start.joined ? NOW : LATER, t(start.joined ? GETTING : GET_LATER), !start.joined ? "" : fails ? again : start.getting ? t(*start.getting) : "");
    row(LATER, t(READY), "");
    text(M, 456, start.problem, bold26, BLACK, false, W - 2 * M);
    if (isNew || fails) text(M, 508, t(!fails ? OR_BACK : isNew ? OR_BOTH : OR_SETUP), medium24, GRAY, false, W - 2 * M);
}

void Screen::Menu::move(int step) {
    do selected = (Choice)((selected + CHOICE_COUNT + step) % CHOICE_COUNT);
    while (selected == INSTALL && newVersion.empty());
}

void Screen::drawMenu(const Menu &menu) {
    memset(px, 0xFF, FRAME_BYTES);
    title(ICON_GEAR, t(MENU), format(t(VERSION_NOW), menu.version.c_str()));
    const Options &o = options;
    const struct { Icon icon; std::string name, value; } rows[CHOICE_COUNT] = {
        {ICON_DOWNLOAD, format(t(INSTALL_NOW), menu.newVersion.c_str()), ""},
        {ICON_REFRESH, t(GET_DATA), menu.busy ? t(UPDATING) : menu.fetchedAt == NEVER ? "" : format(t(UPDATED_AT), shortClock(menu.fetchedAt).c_str())},
        {ICON_WIFI, t(SETTINGS), t(ON_PHONE)},
        {ICON_CONTRAST, t(COLORS), t(o.dark ? DARK_COLORS : LIGHT_COLORS)},
        {ICON_MOON, t(NIGHT_PAUSE), o.night ? shortClock(o.nightStart) + "–" + shortClock(o.nightEnd) : t(OFF)},
        {ICON_GLOBE, t(SCREEN_LANGUAGE), t(THIS_LANGUAGE)},
        {ICON_TURN, t(UPSIDE_DOWN), t(menu.rotated ? ON : OFF)},
        {ICON_POWER, t(TURN_IT_OFF), ""},
        {ICON_BACK, t(GO_BACK), ""},
    };
    constexpr int ROW = 42;
    int y = 108;
    for (int i = menu.newVersion.empty() ? REFRESH : INSTALL; i < CHOICE_COUNT; i++, y += ROW) {
        const bool on = i == menu.selected;
        if (on) fill(M, y, W - M, y + ROW, BLACK);
        icon(M + 16, y + 9, rows[i].icon, 2, on ? WHITE : BLACK);
        int w = text(W - M - 16, y + 30, rows[i].value, medium26, on ? WHITE : GRAY, true);
        text(M + 58, y + 30, rows[i].name, on ? bold26 : medium26, on ? WHITE : BLACK, false, W - 2 * M - 58 - w - 32);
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
    if (options.dark) {                           // scanners want black on white, with its border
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
