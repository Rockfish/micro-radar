#include "app/StatesParser.h"

#include <ArduinoJson.h>
#include <cctype>

// The reply is {"time":N,"states":[[...],[...]]}, or "states":null when the box is empty, so an
// aircraft is exactly what sits at the third level of nesting.
constexpr int RECORD_DEPTH = 3;
constexpr size_t MAX_RECORD = 1024; // normally about 130 bytes

void StatesParser::Feed(const char* data, size_t size)
{
    for (size_t i = 0; i < size && !failed; i++) Consume(data[i]);
}

void StatesParser::Consume(char c)
{
    if (!started) {
        if (isspace(static_cast<unsigned char>(c))) return;
        if (c != '{') { failed = true; return; } // an HTML error page, say
        started = true;
    }

    if (inString) {
        if (escaped) escaped = false;
        else if (c == '\\') escaped = true;
        else if (c == '"') inString = false;
    } else if (c == '"') {
        inString = true;
    } else if (c == '[' || c == '{') {
        depth++;
    }

    if (depth >= RECORD_DEPTH) {
        record += c;
        if (record.size() > MAX_RECORD) { failed = true; return; }
    }

    if (!inString && (c == ']' || c == '}')) {
        if (depth == RECORD_DEPTH) ParseRecord();
        depth--;
    }
}

void StatesParser::ParseRecord()
{
    JsonDocument s;
    const bool bad = bool(deserializeJson(s, record));
    record.clear();
    if (bad) { failed = true; return; }

    if (s[5].isNull() || s[6].isNull() || (s[8] | false)) return; // no position, or on the ground
    if (aircraft.size() >= MAX_AIRCRAFT) { truncated = true; return; }

    Aircraft a;
    a.icao24 = s[0] | "";
    a.callsign = s[1] | "";
    a.callsign.erase(a.callsign.find_last_not_of(' ') + 1);
    a.country = s[2] | "";
    a.timePosition = s[3] | 0L;
    a.lastContact = s[4] | 0L;
    a.longitude = s[5];
    a.latitude = s[6];
    a.hasAltitude = !s[7].isNull() || !s[13].isNull();
    a.altitude = s[7] | (s[13] | 0.0f);
    a.velocity = s[9] | 0.0f;
    a.trueTrack = s[10] | 0.0f;
    a.verticalRate = s[11] | 0.0f;
    a.squawk = s[14] | "";
    aircraft.push_back(std::move(a));
}
