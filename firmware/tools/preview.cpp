// Draws a page on a computer, with the same code as the board:
//   preview state.json out.pgm [main|calendar|printer|mail|weather|claude|notices|menu|off|install|start] [now] [battery] [alone | problem] [ru] [12h] [dark] [case] [asleep]
//   If state.json has "weather", that is an answer of Open-Meteo.
//   "events" is what the notices page tells, see below.
//   "sessions" is what claude_usage.sh says, but in local time.
//   "own_mail" and "letters" are what the board has read itself.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ArduinoJson.h>

#include <fstream>
#include <sstream>

#include "core/version.h"
#include "ui/screen.h"

int main(int argc, char **argv) {
    if (argc < 3) return fprintf(stderr, "usage: preview state.json out.pgm [page] [now] [battery] [alone | problem] [ru] [12h] [dark] [case]\n"), 2;
    std::stringstream json;
    json << std::ifstream(argv[1]).rdbuf();
    State state;
    bool caseButtons = false, asleep = false;
    for (; argc > 3; argc--) {
        if (!strcmp(argv[argc - 1], "ru")) state.options.russian = true;
        else if (!strcmp(argv[argc - 1], "12h")) state.options.hours12 = true;
        else if (!strcmp(argv[argc - 1], "dark")) state.options.dark = true;
        else if (!strcmp(argv[argc - 1], "case")) caseButtons = true;
        else if (!strcmp(argv[argc - 1], "asleep")) asleep = true;
        else break;
    }
    if (const char *main = getenv("LAYOUT")) state.options.main = main;     // see Options::main
    if (!parseState(json.str().c_str(), state)) return fprintf(stderr, "%s: bad state\n", argv[1]), 1;

    const char *names[] = {"main", "calendar", "printer", "mail", "weather", "claude", "notices"};
    int page = 0;
    for (int i = 0; argc > 3 && i < PAGE_COUNT; i++) {
        if (!strcmp(argv[3], names[i])) page = i;
    }
    Minutes now = parseTime(argc > 4 ? argv[4] : "2026-12-22T14:20");
    JsonDocument doc;
    deserializeJson(doc, json.str());
    if (doc["weather"].is<JsonObject>()) {
        std::string weather;
        serializeJson(doc["weather"], weather);
        if (!parseForecast(weather.c_str(), now, state.weather)) return fprintf(stderr, "%s: bad weather\n", argv[1]), 1;
        state.place = doc["place"] | "";
    }
    Notices notices;
    for (JsonObject n : doc["events"].as<JsonArray>()) {
        const std::string what = n["what"] | "";
        const Notice event = what == "print_done" ? Notice::PRINT_DONE : what == "mail_works" ? Notice::MAIL_WORKS : Notice::NEW_VERSION;
        notices.add(event, parseTime(n["at"]), n["value"] | 0);
    }
    for (JsonObject m : doc["own_mail"].as<JsonArray>()) state.ownMail.push_back({m["name"] | "", m["unread"] | -1});
    for (JsonObject m : doc["letters"].as<JsonArray>()) {
        state.letters.push_back({parseTime(m["at"]), m["from"] | "", m["subject"] | "", m["mailbox"] | ""});
    }
    if (doc["sessions"].is<JsonObject>()) {         // an answer of claude_usage.sh, but in local time
        std::string sessions;
        serializeJson(doc["sessions"], sessions);
        if (!parseUsage(sessions.c_str(), 0, state.ownUsage, state.sessions, now)) return fprintf(stderr, "%s: bad sessions\n", argv[1]), 1;
    }
    static uint8_t frame[FRAME_BYTES];
    Screen screen(frame, state, now);
    screen.caseButtons = caseButtons;
    screen.asleep = asleep;
    screen.notices = notices;
    if (argc > 5) screen.battery = atoi(argv[5]);
    if (argc > 6) {
        if (strcmp(argv[6], "alone")) screen.problem = argv[6];
        else screen.connected = false;
    }
    if (argc > 3 && !strcmp(argv[3], "menu")) {
        Screen::Menu menu;
        menu.version = "0.13.0";
        menu.newVersion = VERSION;
        menu.fetchedAt = now;
        menu.begin(caseButtons);
        screen.drawMenu(menu);
    } else if (argc > 3 && !strcmp(argv[3], "off")) {
        screen.drawOff();
    } else if (argc > 3 && !strcmp(argv[3], "install")) {
        screen.drawInstall(VERSION, 70, 1);
    } else if (argc > 3 && !strcmp(argv[3], "start")) {
        static const Text MAIL = {"mail", "почта"};
        Screen::Start start;
        start.version = VERSION;
        start.network = "Home";
        start.joined = screen.problem.empty();
        start.getting = &MAIL;
        start.problem = screen.problem;
        start.minutes = 4;
        screen.drawStart(start);
    } else {
        screen.draw((Page)page);
    }
    if (state.options.dark) {                       // the board does it in Board::show()
        for (uint8_t &two : frame) two = ~two;
    }

    FILE *out = fopen(argv[2], "wb");
    if (!out) return perror(argv[2]), 1;
    fprintf(out, "P5 %d %d 255\n", W, H);
    for (uint8_t two : frame) {
        fputc((two & 15) * 17, out);
        fputc((two >> 4) * 17, out);
    }
    return fclose(out);
}
