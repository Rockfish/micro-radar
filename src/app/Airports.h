#pragma once

struct Place {
    const char* code; // shown on the button; at most 4 characters
    const char* name;
    double latitude;
    double longitude;
};

// The on-screen list, in order. Up to 6 fit with the optional HOME entry. First one is the default.
constexpr Place AIRPORTS[] = {
    { "SRQ", "Sarasota Bradenton", 27.3946, -82.5544 },
    { "TPA", "Tampa", 27.9755, -82.5332 },
    { "PIE", "St Pete-Clearwater", 27.9102, -82.6874 },
    { "RSW", "Southwest Florida", 26.5347, -81.7528 },
    { "MCO", "Orlando", 28.4294, -81.3090 },
    { "MIA", "Miami", 25.7960, -80.2898 },
};
