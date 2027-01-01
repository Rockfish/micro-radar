// Desktop host: the same RadarApp the device runs, in an SDL window or straight to a PNG.
#include <ArduinoJson.h>
#include <LovyanGFX.hpp>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

#include "app/RadarApp.h"
#include "platform/sim/CurlHttp.h"

// Same panel the board has, in portrait.
constexpr int PANEL_WIDTH = 240;
constexpr int PANEL_HEIGHT = 320;

struct Options {
    std::string config = "sim.json";
    std::string replay;           // serve this JSON file instead of the network
    std::string record;           // save each live response here
    std::string shot;             // no window: write a PNG and exit
    uint32_t atMs = 5000;         // simulated time of the PNG
    int scale = 2;
    std::vector<Touch> taps;      // with --shot: pressed in order before the picture
    std::map<std::string, std::string> overrides;
};

static Options options;

static bool ParseArgs(int argc, char** argv);
static int RunWindow(bool* running);
static int RunShot();

#ifndef PIO_UNIT_TESTING
int main(int argc, char** argv)
{
    if (!ParseArgs(argc, argv)) {
        fprintf(stderr,
                "usage: program [--config sim.json] [--airport SRQ | --lat N --lon N] [--range NM] [--scale 1-6]\n"
                "               [--replay states.json | --record states.json]\n"
                "               [--shot out.png [--tap X,Y]... [--at milliseconds]]\n");
        return 2;
    }
    if (!options.shot.empty()) return RunShot();
    // SDL owns the main thread on macOS, so the app runs on a second one.
    return lgfx::Panel_sdl::main(RunWindow);
}
#endif

static bool ParseArgs(int argc, char** argv)
{
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) return false;
        const std::string name = argv[i], value = argv[i + 1];
        if (name == "--config") options.config = value;
        else if (name == "--replay") options.replay = value;
        else if (name == "--record") options.record = value;
        else if (name == "--shot") options.shot = value;
        else if (name == "--at") options.atMs = std::strtoul(value.c_str(), nullptr, 10);
        else if (name == "--scale") options.scale = std::max(1, std::min(6, std::atoi(value.c_str())));
        else if (name == "--lat") options.overrides["latitude"] = value;
        else if (name == "--lon") options.overrides["longitude"] = value;
        else if (name == "--range") options.overrides["range-nm"] = value;
        else if (name == "--airport") options.overrides["airport"] = value;
        else if (name == "--tap") {
            Touch tap{ true };
            if (sscanf(value.c_str(), "%d,%d", &tap.x, &tap.y) != 2) return false;
            options.taps.push_back(tap);
        }
        else return false;
    }
    if (options.overrides.count("latitude") && !options.overrides.count("airport"))
        options.overrides["airport"] = HOME_CODE;
    return true;
}

static std::string ReadFile(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// Same keys as the device's settings page, read from a JSON file; command line wins. An OpenSky
// login missing from that file comes from credentials.json, as OpenSky's site supplies it.
// Changes made on screen last until exit; the file is never written.
class FileSettings : public Settings {
public:
    FileSettings()
    {
        deserializeJson(doc, ReadFile(options.config));
        LoadCredentials();
    }
    std::string Get(const char* key) override
    {
        auto found = options.overrides.find(key);
        return found != options.overrides.end() ? found->second : std::string(doc[key] | "");
    }
    void Set(const char* key, const std::string& value) override { options.overrides[key] = value; }

private:
    void LoadCredentials()
    {
        if (!Get("opensky-id").empty() || !std::ifstream("credentials.json")) return;
        JsonDocument credentials;
        deserializeJson(credentials, ReadFile("credentials.json"));
        const std::string id = credentials["clientId"] | "", secret = credentials["clientSecret"] | "";
        if (id.empty() || secret.empty()) {
            Log("[WARN] credentials.json is empty or lacks clientId and clientSecret; ignoring it\n");
            return;
        }
        doc["opensky-id"] = id;
        doc["opensky-secret"] = secret;
    }

    JsonDocument doc;
};

class SimHttp : public HttpClient {
public:
    HttpResponse Get(const std::string& url, const HttpHeaders& headers, const BodySink& onBody) override
    {
        if (!options.replay.empty()) {
            const std::string body = ReadFile(options.replay);
            onBody(body.data(), body.size());
            HttpResponse response;
            response.status = body.empty() ? 404 : 200;
            return response;
        }
        std::string copy;
        const HttpResponse response = live.Get(url, headers, [&](const char* data, size_t size) {
            copy.append(data, size);
            onBody(data, size);
        });
        Log("[GET] %d, %zu bytes\n", response.status, copy.size());
        if (response.Ok() && !options.record.empty()) std::ofstream(options.record) << copy;
        return response;
    }
    HttpResponse Post(const std::string& url, const std::string& body, const HttpHeaders& headers) override
    {
        return options.replay.empty() ? live.Post(url, body, headers) : HttpResponse{};
    }

private:
    CurlHttp live;
};

class SimDisplay : public lgfx::LGFX_Device {
public:
    SimDisplay()
    {
        auto cfg = panel.config();
        cfg.memory_width = cfg.panel_width = PANEL_WIDTH;
        cfg.memory_height = cfg.panel_height = PANEL_HEIGHT;
        panel.config(cfg);
        panel.setScaling(options.scale, options.scale);
        panel.setWindowTitle("Micro Radar");
        setPanel(&panel);
    }

private:
    lgfx::Panel_sdl panel;
};

static int RunWindow(bool* running)
{
    SimDisplay display;
    SimHttp http;
    FileSettings settings;
    RadarApp app(display, http, settings);
    display.init();
    app.Begin();
    while (*running) {
        int x = 0, y = 0;
        const bool down = display.getTouch(&x, &y);
        app.Frame(lgfx::millis(), { down, x, y });
        lgfx::delay(16);
    }
    return 0;
}

// Draws into memory at the panel's colour depth, stepping a fake clock, so the result is
// repeatable and needs no screen.
static int RunShot()
{
    lgfx::LGFX_Sprite canvas;
    canvas.setColorDepth(16);
    if (!canvas.createSprite(PANEL_WIDTH, PANEL_HEIGHT)) return 1;
    SimHttp http;
    FileSettings settings;
    RadarApp app(canvas, http, settings);
    app.Begin();

    uint32_t nowMs = 0;
    auto settle = [&] { // submit whatever is due, wait for it, show it
        app.Frame(nowMs);
        app.WaitForFetch();
        app.Frame(nowMs);
    };
    settle();
    for (const Touch& tap : options.taps) {
        for (int frame = 0; frame < 2; frame++) app.Frame(nowMs += 33, tap);
        for (int frame = 0; frame < 2; frame++) app.Frame(nowMs += 33);
        settle();
    }
    nowMs = std::max(nowMs, options.atMs);
    settle();

    size_t size = 0;
    void* png = canvas.createPng(&size, 0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    std::ofstream out(options.shot, std::ios::binary);
    if (png) out.write(static_cast<char*>(png), size);
    free(png);
    if (!png || !out) {
        fprintf(stderr, "could not write %s\n", options.shot.c_str());
        return 1;
    }
    return 0;
}

void Log(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
}
