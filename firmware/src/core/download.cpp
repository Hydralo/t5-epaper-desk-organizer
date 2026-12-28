#include "core/download.h"

#include <algorithm>

#include "core/journal.h"

std::string Download::run(const FileServer &server, const Take &take) {
    static uint8_t piece[PIECE];
    int filled = 0, code = 0;
    auto percent = [&] { return size ? int(int64_t(done + filled) * 100 / size) : 0; };
    const uint32_t start = server.now();
    for (int tries = 0; tries < TRIES && server.now() - start < LONGEST; tries++) {
        if (tries) server.wait(std::min(1000 << tries, 15000));
        const int from = done + filled;
        int rest = 0;
        code = 0;
        if (!server.open(from, rest, code)) {
            server.broke(percent(), code);
            if (code >= 400 && code < 500 && code != 408 && code != 429) break;     // asking again does not help
            continue;
        }
        if (!size) size = rest;
        if (from + rest != size) {                              // not the part that was asked for
            server.broke(percent(), code);
            continue;
        }

        int why = SILENT;
        for (uint32_t heard = server.now(); server.now() - heard < SILENCE && server.now() - start < LONGEST;) {
            const int got = server.read(piece + filled, std::min(PIECE - filled, size - done - filled));
            if (got < 0) {
                why = HUNG_UP;
                break;
            }
            if (!got) {
                server.wait(5);
                continue;
            }
            tries = 0;
            filled += got;
            if (filled == PIECE || done + filled == size) {
                const std::string error = take(piece, filled);
                if (!error.empty()) return error;
                done += filled;
                filled = 0;
                if (done == size) return "";
            }
            heard = server.now();                               // after the flash and the screen, they take time too
        }
        server.broke(percent(), why);
    }
    if (!size) return "GitHub does not answer (" + std::to_string(code) + ")";
    return "The connection broke at " + std::to_string(percent()) + "%";
}
