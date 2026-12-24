// Draws a page on a computer, with the same code as the board:
//   preview state.json out.pgm [main|calendar|printer|claude] [now] [battery] [no-ha | problem] [ru] [12h]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <sstream>

#include "../src/screen.h"

int main(int argc, char **argv) {
    if (argc < 3) return fprintf(stderr, "usage: preview state.json out.pgm [page] [now] [battery] [no-ha | problem] [ru] [12h]\n"), 2;
    std::stringstream json;
    json << std::ifstream(argv[1]).rdbuf();
    State state;
    while (argc > 3 && (!strcmp(argv[argc - 1], "ru") || !strcmp(argv[argc - 1], "12h"))) {
        (argv[argc - 1][0] == 'r' ? state.options.russian : state.options.hours12) = true;
        argc--;
    }
    if (!parseState(json.str().c_str(), state)) return fprintf(stderr, "%s: bad state\n", argv[1]), 1;

    const char *names[] = {"main", "calendar", "printer", "claude"};
    int page = 0;
    for (int i = 0; argc > 3 && i < PAGE_COUNT; i++) {
        if (!strcmp(argv[3], names[i])) page = i;
    }
    Minutes now = parseTime(argc > 4 ? argv[4] : "2026-12-22T14:20");
    static uint8_t frame[FRAME_BYTES];
    Screen screen(frame, state, now);
    if (argc > 5) screen.battery = atoi(argv[5]);
    if (argc > 6) {
        if (strcmp(argv[6], "no-ha")) screen.problem = argv[6];
        else screen.homeAssistant = false;
    }
    screen.draw((Page)page);

    FILE *out = fopen(argv[2], "wb");
    if (!out) return perror(argv[2]), 1;
    fprintf(out, "P5 %d %d 255\n", W, H);
    for (uint8_t two : frame) {
        fputc((two & 15) * 17, out);
        fputc((two >> 4) * 17, out);
    }
    return fclose(out);
}
