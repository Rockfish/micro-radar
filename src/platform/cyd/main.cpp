#include <Arduino.h>
#include <WiFiManager.h>
#include <esp_pthread.h>

#include <cstdarg>

#include "app/RadarApp.h"
#include "platform/cyd/ArduinoHttp.h"
#include "platform/cyd/ConfigServer.h"
#include "platform/cyd/CydDisplay.h"
#include "platform/cyd/NvsSettings.h"

static CydDisplay display;
static ArduinoHttp http;
static NvsSettings settings;
static RadarApp app(display, http, settings);

static void ConnectWiFi();
static void ConfigureFetchThread();
static Touch ReadTouch();
static void LogMemory();

void setup()
{
    Serial.begin(115200);
    display.init();
    ConnectWiFi();
    ConfigServer::Begin(settings);
    ConfigureFetchThread();
    app.Begin();
}

void loop()
{
    ConfigServer::RestartIfRequested();
    app.Frame(millis(), ReadTouch());
    LogMemory();
    delay(1); // lets the idle task run, which feeds the watchdog
}

// Joins the saved network, or opens a hotspot with a setup page if there isn't one.
static void ConnectWiFi()
{
    constexpr const char* HOTSPOT = "MicroRadar-Setup";
    auto message = [](const char* a, const char* b, const char* c) {
        display.fillScreen(TFT_BLACK);
        display.setTextColor(TFT_GREEN);
        const int x = display.width() / 2, y = display.height() / 2, lineHeight = display.fontHeight() + 10;
        display.drawCenterString(a, x, y - lineHeight);
        display.drawCenterString(b, x, y);
        display.drawCenterString(c, x, y + lineHeight);
    };
    message("", "Connecting to WiFi...", "");

    WiFiManager wifi;
    wifi.setTitle("Micro Radar - Setup WiFi");
    wifi.setAPCallback([&](WiFiManager*) { message("- SETUP -", "Connect to this WiFi hotspot:", HOTSPOT); });
    wifi.autoConnect(HOTSPOT);
    Log("WiFi up, http://%s\n", WiFi.localIP().toString().c_str());
}

// Applies to the std::thread that app.Begin() starts from this task. The default stack (about
// 3 KB) is too small for a TLS handshake. Core 0 is Wi-Fi's; drawing stays on core 1.
static void ConfigureFetchThread()
{
    esp_pthread_cfg_t cfg = esp_pthread_get_default_config();
    cfg.stack_size = 12 * 1024;
    cfg.prio = 1;
    cfg.pin_to_core = 0;
    cfg.thread_name = "fetch";
    esp_pthread_set_cfg(&cfg);
}

static Touch ReadTouch()
{
    int32_t x = 0, y = 0;
    const bool down = display.getTouch(&x, &y);
    return { down, int(x), int(y) };
}

// The largest block is what matters: TLS and the frame buffer each need a big one.
static void LogMemory()
{
    static uint32_t lastMs = 0;
    if (millis() - lastMs < 60000) return;
    lastMs = millis();
    Log("[MEM] free %u, largest block %u, lowest ever %u\n", unsigned(ESP.getFreeHeap()),
        unsigned(ESP.getMaxAllocHeap()), unsigned(ESP.getMinFreeHeap()));
}

void Log(const char* format, ...)
{
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Serial.print(line);
}
