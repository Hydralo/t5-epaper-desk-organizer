#include "data/weather.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <strings.h>

#include <algorithm>

#include "data/state.h"

const Weather::Hour *Weather::hour(int32_t now) const {
    int i = now < firstHour ? -1 : (now - firstHour) / 60;
    return at != NEVER && i >= 0 && i < hourCount ? &hours[i] : nullptr;
}

const Weather::Day *Weather::day(int32_t now) const {
    int i = now < firstDay ? -1 : (now - firstDay) / DAY;
    return at != NEVER && i >= 0 && i < dayCount ? &days[i] : nullptr;
}

// https://open-meteo.com/en/docs, "WMO Weather interpretation codes"
Sky skyOf(uint8_t code) {
    if (code <= 1) return SKY_CLEAR;
    if (code == 2) return SKY_PARTLY;
    if (code == 3) return SKY_CLOUDY;
    if (code >= 95) return SKY_STORM;
    if (code == 85 || code == 86 || (code >= 71 && code <= 77)) return SKY_SNOW;
    if (code >= 61) return SKY_RAIN;
    if (code >= 51) return SKY_DRIZZLE;
    return code >= 45 ? SKY_FOG : SKY_CLOUDY;
}

Icon iconOf(uint8_t code, bool light) {
    switch (skyOf(code)) {
        case SKY_CLEAR: return light ? ICON_SUN : ICON_MOON;
        case SKY_PARTLY: return light ? ICON_PARTLY : ICON_PARTLY_NIGHT;
        case SKY_FOG: return ICON_FOG;
        case SKY_DRIZZLE: case SKY_RAIN: return ICON_RAIN;
        case SKY_SNOW: return ICON_SNOW;
        case SKY_STORM: return ICON_STORM;
        default: return ICON_CLOUD;
    }
}

std::string forecastPath(const Place &place, bool fahrenheit) {
    char start[80];
    // Two digits are about a kilometer: enough for the weather, and not an address.
    snprintf(start, sizeof(start), "/v1/forecast?latitude=%.2f&longitude=%.2f", place.latitude, place.longitude);
    return std::string(start) +
           "&current=apparent_temperature,relative_humidity_2m,wind_speed_10m"
           "&hourly=temperature_2m,weather_code,is_day&forecast_hours=" + std::to_string(Weather::HOURS) +
           "&daily=temperature_2m_min,temperature_2m_max,weather_code,precipitation_probability_max,sunrise,sunset"
           "&forecast_days=" + std::to_string(Weather::DAYS) + "&timezone=auto" +
           (fahrenheit ? "&temperature_unit=fahrenheit&wind_speed_unit=mph" : "&wind_speed_unit=ms");
}

static std::string trim(const std::string &s) {
    size_t from = s.find_first_not_of(' '), to = s.find_last_not_of(' ');
    return from == std::string::npos ? "" : s.substr(from, to - from + 1);
}

std::string placePath(const std::string &query) {
    std::string out = "/v1/search?count=20&name=";
    bool russian = false;
    for (unsigned char c : trim(query.substr(0, query.find(',')))) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%%%02X", c);
        out += hex;
        // Names in Cyrillic are found only in that language.
        if (c == 0xD0 || c == 0xD1) russian = true;
    }
    return out + (russian ? "&language=ru" : "");
}

static int rounded(JsonVariantConst v) { return lroundf(v | 0.0f); }

bool parseForecast(const char *json, int32_t now, Weather &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    JsonVariantConst current = doc["current"], hourly = doc["hourly"], daily = doc["daily"];
    Weather w;
    w.firstHour = parseTime(hourly["time"][0]);
    w.firstDay = parseTime(daily["time"][0]);
    if (w.firstHour == NEVER || w.firstDay == NEVER) return false;
    w.at = now;
    w.feels = rounded(current["apparent_temperature"]);
    w.humidity = rounded(current["relative_humidity_2m"]);
    w.wind = std::min(rounded(current["wind_speed_10m"]), 255);
    w.fahrenheit = doc["daily_units"]["temperature_2m_min"] == "°F";
    // A missing number ends the list: better no forecast than a wrong one.
    for (; w.hourCount < Weather::HOURS && !hourly["temperature_2m"][w.hourCount].isNull(); w.hourCount++) {
        int i = w.hourCount;
        w.hours[i] = {(int16_t)rounded(hourly["temperature_2m"][i]), hourly["weather_code"][i] | (uint8_t)3,
                      (hourly["is_day"][i] | 1) != 0};
    }
    for (; w.dayCount < Weather::DAYS && !daily["temperature_2m_max"][w.dayCount].isNull(); w.dayCount++) {
        int i = w.dayCount;
        Minutes sunrise = parseTime(daily["sunrise"][i]), sunset = parseTime(daily["sunset"][i]);
        w.days[i] = {(int16_t)rounded(daily["temperature_2m_min"][i]), (int16_t)rounded(daily["temperature_2m_max"][i]),
                     daily["weather_code"][i] | (uint8_t)3, daily["precipitation_probability_max"][i] | (int8_t)-1,
                     (int16_t)(sunrise == NEVER ? -1 : sunrise % DAY), (int16_t)(sunset == NEVER ? -1 : sunset % DAY)};
    }
    if (!w.hourCount || !w.dayCount) return false;
    out = w;
    return true;
}

bool parsePlace(const char *json, const std::string &query, Place &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    size_t comma = query.find(',');
    std::string hint = comma == std::string::npos ? "" : trim(query.substr(comma + 1));
    // The best known place comes first.
    for (JsonVariantConst r : doc["results"].as<JsonArrayConst>()) {
        bool match = hint.empty();
        for (const char *key : {"admin1", "admin2", "country", "country_code"}) {
            const char *value = r[key];
            if (value && !strcasecmp(value, hint.c_str())) match = true;
        }
        const char *name = r["name"];
        if (!match || !name || !r["latitude"].is<float>() || !r["longitude"].is<float>()) continue;
        out = {name, r["latitude"], r["longitude"]};
        return true;
    }
    return false;
}
