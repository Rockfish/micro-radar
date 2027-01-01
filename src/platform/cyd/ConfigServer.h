#pragma once

#include "platform/cyd/NvsSettings.h"

// The settings page at http://microradar.local
namespace ConfigServer {
    void Begin(NvsSettings& settings);
    void RestartIfRequested(); // call from loop()
}
