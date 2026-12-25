#pragma once
#include <stdint.h>

#include <string>

#include "ui/icons.h"

// The forecast of Open-Meteo, small enough to survive deep sleep in RTC memory.
struct Weather {
    static constexpr int HOURS = 30, DAYS = 7;
    struct Hour { int16_t degrees; uint8_t code; bool light; };
    struct Day { int16_t low, high; uint8_t code; int8_t rain; int16_t sunrise, sunset; };  // rain in percent, sun in minutes

    int32_t at = -1;                        // when it was asked for, local minutes since 1970; -1: never
    int16_t feels = 0;
    uint8_t wind = 0, humidity = 0;
    bool fahrenheit = false;                // and miles per hour instead of m/s
    int32_t firstHour = 0, firstDay = 0;    // minutes since 1970 of hours[0] and days[0]
    uint8_t hourCount = 0, dayCount = 0;
    Hour hours[HOURS] = {};
    Day days[DAYS] = {};

    // The hour and the day of `now`, null if the forecast does not reach that far.
    const Hour *hour(int32_t now) const;
    const Day *day(int32_t now) const;
    bool known(int32_t now) const { return hour(now) && day(now); }
};

struct Place {
    std::string name;
    float latitude, longitude;
    Place(std::string name = "", float latitude = 0, float longitude = 0)
        : name(name), latitude(latitude), longitude(longitude) {}
};

enum Sky { SKY_CLEAR, SKY_PARTLY, SKY_CLOUDY, SKY_FOG, SKY_DRIZZLE, SKY_RAIN, SKY_SNOW, SKY_STORM };
Sky skyOf(uint8_t code);                    // of a WMO weather code
Icon iconOf(uint8_t code, bool light);

// What to ask for, without the host. `query` is what the owner typed: a city
// or an American ZIP code, with a state or a country after a comma if need be.
std::string forecastPath(const Place &place, bool fahrenheit);
std::string placePath(const std::string &query);

// Read the answers. False if they are something else, or nothing was found.
bool parseForecast(const char *json, int32_t now, Weather &out);
bool parsePlace(const char *json, const std::string &query, Place &out);
