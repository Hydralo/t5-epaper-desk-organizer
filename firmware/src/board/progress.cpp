#include "board/progress.h"

#include "board/board.h"

ChangingPage::ChangingPage(const Options &options) : before(static_cast<uint8_t *>(ps_malloc(FRAME_BYTES))) { state.options = options; }

ChangingPage::~ChangingPage() { free(before); }

void ChangingPage::show() {
    const bool whole = first || !before;
    first = false;
    if (!whole) Board::showChange(before);
    if (before) memcpy(before, Board::frame(), FRAME_BYTES);
    if (whole) Board::show();                       // changes the frame
}

Progress::Progress(const String &version, const Options &options) : ChangingPage(options), version(version), mood(esp_random() / 2) { show(0); }

void Progress::show(int percent) {
    if (percent / 10 == step || !Board::frame()) return;
    step = percent / 10;
    Screen(Board::frame(), state, 0).drawInstall(version.c_str(), step * 10, mood + step);
    ChangingPage::show();
}

void StartPage::show() {
    if (!Board::frame()) return;
    Screen(Board::frame(), state, 0).drawStart(start);
    ChangingPage::show();
}
