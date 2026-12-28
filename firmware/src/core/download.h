#pragma once
#include <stddef.h>
#include <stdint.h>

#include <functional>
#include <string>

// Fetches a file over a network that may break off: waits for a while, then
// connects again and goes on where it stopped.
//
// Pure logic, tested in tools/test.cpp. The network is in board/updater.cpp.
struct FileServer {
    // Asks for the file from that byte on: how many bytes will follow, and the
    // code of HTTP, negative if there was no answer.
    std::function<bool(int from, int &size, int &code)> open;
    std::function<int(uint8_t *to, int size)> read;     // 0: nothing yet, negative: it broke off
    std::function<void(uint32_t ms)> wait;
    std::function<uint32_t()> now;                      // milliseconds
    std::function<void(int percent, int why)> broke;    // Break or code of HTTP, for the journal
};

struct Download {
    static constexpr int PIECE = 4096, TRIES = 6;       // tries in a row that bring nothing
    static constexpr uint32_t SILENCE = 15000, LONGEST = 10 * 60000;

    int done = 0, size = 0;                             // bytes

    // Hands over full pieces, only the last one may be shorter. What it answers ends the download.
    using Take = std::function<std::string(uint8_t *data, int size)>;
    std::string run(const FileServer &server, const Take &take);    // the error, empty: all of it is there
};
