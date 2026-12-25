#include "board/progress.h"

#include "board/board.h"

Progress::Progress(const String &version, const Options &options)
    : version(version), mood(esp_random() / 2), before(static_cast<uint8_t *>(ps_malloc(FRAME_BYTES))) {
    state.options = options;
    show(0);
}

Progress::~Progress() { free(before); }

void Progress::show(int percent) {
    if (percent / 10 == step || !Board::frame()) return;
    const bool first = step < 0;
    step = percent / 10;
    Screen(Board::frame(), state, 0).drawInstall(version.c_str(), step * 10, mood + step);
    if (!first && before) Board::showChange(before);
    if (before) memcpy(before, Board::frame(), FRAME_BYTES);
    if (first || !before) Board::show();            // changes the frame
}
