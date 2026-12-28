#include "ui/widgets/widget.h"

#include <algorithm>

static const Text PRINTER = {"Printer", "Принтер"};
static const Text PREPARING = {"Preparing", "Подготовка"};
static const Text PAUSED = {"Paused", "Пауза"};
static const Text FAILED = {"Print failed", "Ошибка печати"};
static const Text FINISHED = {"Print finished", "Печать готова"};
static const Text DONE_AT = {"done at %s", "готово в %s"};
static const Text LAYER = {"layer %d of %d", "слой %d из %d"};
static const Text NOT_PRINTING = {"not printing", "не печатает"};
static const Text EMPTY = {"empty", "пусто"};
static const Text NOZZLE = {"nozzle %d°", "сопло %d°"};
static const Text BED = {"bed %d°", "стол %d°"};
static const Text CHAMBER = {"chamber %d°", "камера %d°"};
static const Text DRYING = {"drying, %d:%02d left", "сушка, ещё %d:%02d"};
static const Text HOLDER = {"External", "Внешняя"};
static const Text PRINT_PAUSED = {"Print paused", "Печать на паузе"};
static const Text NEEDS_HELP = {"The printer needs you", "Принтер ждёт тебя"};
static const Text GRAMS = {"%d g", "%d г"};

static void swatch(View &v, int x, int y, int size, const Slot &slot, int ink, int paper) {
    v.fill(x, y, x + size, y + size, ink);
    v.fill(x + 2, y + 2, x + size - 2, y + size - 2, paper);
    v.fill(x + 4, y + 4, x + size - 4, y + size - 4, v.options.dark ? WHITE - slot.shade : slot.shade);    // the real one on both
}

static void block(View &v, int y, int bottom, Span c) {
    const Printer &p = v.s.printer;
    const bool paused = p.status == Printer::PAUSED;
    if (p.status == Printer::FINISHED || p.status == Printer::FAILED) {
        const char *status = v.t(p.status == Printer::FAILED ? FAILED : FINISHED);
        v.heading(y + 40, c, ICON_PRINTER, v.t(PRINTER));
        v.text(c.x0, y + 80, status, bold26);
        v.text(c.x0, y + 120, p.job, medium26, BLACK, false, c.x1 - c.x0);
        return;
    }
    const std::string percent = format("%d%%", p.percent);
    std::string note = paused ? v.t(PAUSED)
                     : p.doneAt == NEVER ? v.t(PREPARING) : format(v.t(DONE_AT), v.when(p.doneAt).c_str());
    v.heading(y + 40, c, ICON_PRINTER, v.t(PRINTER), note, paused);
    int w = v.text(c.x1, y + 80, percent, bold26, BLACK, true);
    v.text(c.x0, y + 80, p.job.empty() ? v.t(PRINTER) : p.job, medium26, BLACK, false, c.x1 - c.x0 - w - 16);
    v.bar(c.x0, y + 96, c.x1, p.percent);
    if (bottom - y <= HALF) return;

    // In a column of its own also how it is going, and what is left on the spool.
    int at = y + 154;
    auto line = [&](const std::string &str) {
        if (str.empty() || at > bottom) return;
        v.text(c.x0, at, str, medium24, GRAY, false, c.x1 - c.x0);
        at += 36;
    };
    if (p.layer && p.layers) line(format(v.t(LAYER), p.layer, p.layers));
    std::string heat = p.nozzle >= 0 ? format(v.t(NOZZLE), p.nozzle) : "";
    if (p.bed >= 0) heat += (heat.empty() ? "" : ", ") + format(v.t(BED), p.bed);
    line(heat);
    at += 14;
    if (at > bottom) return;
    for (const Ams &ams : p.ams) {
        for (const Slot &slot : ams.slots) {
            if (!slot.active || slot.type.empty()) continue;
            swatch(v, c.x0, at - 24, 26, slot, BLACK, WHITE);
            const std::string left = slot.grams >= 0 ? format(v.t(GRAMS), slot.grams) : slot.remain >= 0 ? format("%d%%", slot.remain) : "";
            const int used = v.text(c.x1, at, left, bold26, BLACK, true);
            v.text(c.x0 + 38, at, slot.type, medium26, BLACK, false, c.x1 - c.x0 - 50 - used);
            return;
        }
    }
}

// One spool; the one in use is white on black, like the current event.
static void spool(View &v, int x0, int y0, int x1, int y1, const Slot &slot) {
    const bool big = y1 - y0 >= 90;
    const int ink = slot.active ? WHITE : BLACK, paper = slot.active ? BLACK : WHITE, soft = slot.active ? WHITE : GRAY;
    const int pad = big ? 14 : 9, size = big ? 48 : 26, middle = big ? y0 + pad + size / 2 : (y0 + y1) / 2;
    if (slot.active) v.fill(x0, y0, x1, y1, BLACK);
    else v.frameRect(x0, y0, x1, y1, 2);
    if (slot.type.empty()) {
        v.text(x0 + pad, middle + 9, big ? v.t(EMPTY) : "–", medium26, soft);
        return;
    }

    int x = x0 + pad, y = middle - size / 2;
    swatch(v, x, y, size, slot, ink, paper);
    x += size + (big ? 12 : 8);
    int room = x1 - x - 8;
    std::string left = slot.remain >= 0 ? format("%d%%", slot.remain) : "";
    if (!big) {
        if (room > 120 && !left.empty()) room -= v.text(x1 - pad, middle + 9, left, medium24, soft, true) + 8;
        v.text(x, middle + 9, slot.type, bold24, ink, false, room);
        return;
    }
    v.text(x, y0 + pad + 21, slot.type, bold26, ink, false, room);
    v.text(x, y0 + pad + 48, slot.color, medium24, soft, false, room);
    if (slot.grams >= 0) v.text(x0 + pad, y1 - pad - 28, format(v.t(GRAMS), slot.grams), bold26, ink);
    if (left.empty()) return;
    v.text(x1 - pad, y1 - pad - 28, left, medium24, soft, true);
    v.bar(x0 + pad, y1 - pad - 14, x1 - pad, slot.remain, 14, 10, slot.active);
}

// Units of any number and size: one gets big spools, more of them get a row each.
static void spools(View &v, int top, int bottom) {
    const std::vector<Ams> &units = v.s.printer.ams;
    if (units.empty()) return;
    if (units.size() == 1 && units[0].slots.size() <= 4) {
        const Ams &unit = units[0];
        const int gap = 12, width = (W - 2 * M - 3 * gap) / 4;
        std::string air;
        if (unit.drying > 0) air = format(v.t(DRYING), unit.drying / 60, unit.drying % 60) + "    ";
        if (unit.humidity >= 0) air += format(v.t(HUMIDITY), unit.humidity) + "    ";
        if (unit.temperature >= 0) air += format("%d°", unit.temperature);
        v.text(M, top + 24, unit.name.empty() ? v.t(HOLDER) : unit.name, bold26);
        v.text(W - M, top + 24, air, medium24, GRAY, true);
        for (size_t i = 0; i < unit.slots.size(); i++) {
            int x = M + i * (width + gap);
            spool(v, x, top + 38, x + width, std::min(bottom, top + 188), unit.slots[i]);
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
            int w = v.text(r.x0, base, r.unit->name.empty() ? v.t(HOLDER) : r.unit->name, bold24, BLACK, false, label - (humidity.empty() ? 12 : 72));
            v.text(r.x0 + w + 12, base, humidity, medium24, GRAY);
        }
        // The rows of a cabinet have cells of one width.
        int n = r.unit->slots.size() > most ? most : r.count, width = (r.x1 - r.x0 - label - (n - 1) * gap) / n;
        for (size_t k = 0; k < r.count; k++) {
            int x = r.x0 + label + k * (width + gap);
            spool(v, x, y, x + width, y + height - gap, r.unit->slots[r.from + k]);
        }
    }
}

// In as many lines as it takes, but no more than two.
static void inTwoLines(View &v, int x, int y, int lineHeight, const std::string &str, const Font &font) {
    const int width = W - M - x;
    size_t cut = str.size();
    while (cut != std::string::npos && cut && textWidth(str.substr(0, cut), font) > width) cut = str.rfind(' ', cut - 1);
    if (cut == std::string::npos || !cut) cut = str.size();         // a single long word
    v.text(x, y, str.substr(0, cut), font, BLACK, false, width);
    if (cut < str.size()) v.text(x, y + lineHeight, str.substr(cut + 1), font, BLACK, false, width);
}

static void page(View &v) {
    const Printer &p = v.s.printer;
    std::string heat;
    const std::pair<Text, int> parts[] = {{NOZZLE, p.nozzle}, {BED, p.bed}, {CHAMBER, p.chamber}};
    for (const auto &part : parts) {
        if (part.second >= 0) heat += (heat.empty() ? "" : "    ") + format(v.t(part.first), part.second);
    }
    if (p.status != Printer::PRINTING && p.status != Printer::PAUSED) {
        bool idle = p.status == Printer::NONE;
        const char *status = v.t(idle ? NOT_PRINTING : p.status == Printer::FAILED ? FAILED : FINISHED);
        v.title(ICON_PRINTER, idle || p.job.empty() ? v.t(PRINTER) : p.job, status, !idle);
        if (p.error.empty()) v.text(M, 148, heat, medium26, GRAY);
        else inTwoLines(v, M, 134, 34, p.error, bold26);
        spools(v, 190, 496);
        return;
    }
    std::string note = p.status == Printer::PAUSED ? v.t(PAUSED)
                     : p.doneAt == NEVER ? v.t(PREPARING) : format(v.t(DONE_AT), v.when(p.doneAt).c_str());
    v.title(ICON_PRINTER, p.job.empty() ? v.t(PRINTER) : p.job, note, p.status == Printer::PAUSED);
    v.number(M, 122, format("%d%%", p.percent), 12);
    if (!p.error.empty()) inTwoLines(v, M + 300, 148, 40, p.error, bold26);
    else if (p.layer && p.layers) v.text(W - M, 148, format(v.t(LAYER), p.layer, p.layers), medium26, BLACK, true);
    if (p.error.empty()) v.text(W - M, 204, heat, medium26, GRAY, true);
    v.bar(M, 228, W - M, p.percent, 24, 40);
    spools(v, p.ams.size() == 1 ? 284 : 276, 500);
}

static NoticeSet problems(const View &v) { return v.s.printer.needsHelp() ? bitOf(Notice::PRINT_STOPS) : 0; }

static bool tell(const View &v, Notice what, int, Told &out) {
    const Printer &p = v.s.printer;
    if (what == Notice::PRINT_STOPS) {
        out.icon = ICON_PRINTER;
        out.title = v.t(p.status == Printer::PAUSED ? PRINT_PAUSED : NEEDS_HELP);
        out.text = p.error.empty() ? p.job : p.error;
        return true;
    }
    if (what != Notice::PRINT_FAILED && what != Notice::PRINT_DONE) return false;
    const bool failed = what == Notice::PRINT_FAILED;
    out.icon = ICON_PRINTER;
    out.title = v.t(failed ? FAILED : FINISHED);
    if (p.status == (failed ? Printer::FAILED : Printer::FINISHED)) out.text = failed && !p.error.empty() ? p.error : p.job;
    return true;
}

const Widget PRINTER_WIDGET = {
    .key = "printer",
    .name = PRINTER,
    .place = Widget::COLUMN,
    .on = &Options::printer,
    .hasBlock = [](const View &v) { return v.s.printer.status != Printer::NONE; },
    .block = block,
    .spreads = nullptr,
    .untilMorning = false,
    .corner = nullptr,
    .hasPage = [](const View &v) { return v.s.printer.status != Printer::NONE || !v.s.printer.error.empty() || !v.s.printer.ams.empty(); },
    .page = page,
    .silent = &State::printerError,
    .problems = problems,
    .tell = tell,
};
