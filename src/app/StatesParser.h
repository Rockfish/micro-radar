#pragma once

#include <cstddef>
#include <deque>
#include <string>

#include "app/Aircraft.h"

// Reads an OpenSky /states/all reply in pieces of any size, holding only one aircraft's text at
// a time. Keeps airborne aircraft with a known position. A deque, because it grows without
// needing one large contiguous block.
class StatesParser {
public:
    static constexpr size_t MAX_AIRCRAFT = 200;

    void Feed(const char* data, size_t size);
    bool Complete() const { return started && !failed && depth == 0; }

    std::deque<Aircraft> aircraft;
    bool truncated = false; // more than MAX_AIRCRAFT were sent

private:
    bool started = false;
    bool failed = false;
    bool inString = false;
    bool escaped = false;
    int depth = 0;
    std::string record; // the aircraft array being collected

    void Consume(char c);
    void ParseRecord();
};
