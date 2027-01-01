#include "platform/cyd/ConfigServer.h"

#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>

#include <atomic>

#include "app/RadarConfig.h"

static AsyncWebServer server(80);
static std::atomic<bool> restartRequested{ false };

static String FillTemplate(NvsSettings& settings, const String& name);
static void Save(NvsSettings& settings, AsyncWebServerRequest* request);

// %PLACEHOLDER% tokens are filled in by FillTemplate as the page is served.
static const char CONFIG_HTML[] PROGMEM = R"(
<html>
    <head>
        <meta name="viewport" content="width=device-width, initial-scale=1">
        <title>Configure Micro Radar</title>
        <script src="https://cdn.jsdelivr.net/npm/@tailwindcss/browser@4.3.0"></script>
    </head>
    <body class="font-mono bg-gray-900 text-green-500 min-h-screen p-4 sm:p-0 text-md sm:text-sm">
        <fieldset class="border border-green-500 p-5 w-full max-w-2xl mx-auto sm:m-10">
            <legend class="px-2">Configure Micro Radar</legend>

            <form id="cfg" action="/save" method="POST" class="flex flex-col gap-4 sm:gap-2">

                <div class="flex flex-col sm:flex-row gap-4 sm:gap-5">
                    <label class="flex flex-col sm:flex-row gap-2 flex-1">
                        <span>Latitude:</span>
                        <input
                            name="latitude"
                            type="number"
                            min="-90"
                            step="0.000001"
                            max="90"
                            value='%LATITUDE%'
                            class="border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                    </label>

                    <label class="flex flex-col sm:flex-row gap-2 flex-1">
                        <span>Longitude:</span>
                        <input
                            name="longitude"
                            type="number"
                            min="-180"
                            step="0.000001"
                            max="180"
                            value='%LONGITUDE%'
                            class="border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                    </label>
                </div>

                <p>Optional: your own location, added to the airport list as HOME. Longitudes in the Americas are negative.</p>

                <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>OpenSkyAPI Client ID:</span>
                    <input
                        name="opensky-id"
                        value='%OPENSKY_ID%'
                        class="flex-1 border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                </label>

                <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                    <span>OpenSkyAPI Client Secret:</span>
                    <input
                        name="opensky-secret"
                        type="password"
                        value='%OPENSKY_SECRET%'
                        class="flex-1 border border-green-500 bg-gray-900 w-full px-3 py-2 text-lg sm:text-base sm:px-1 sm:py-0">
                </label>

                <div class="flex flex-col sm:flex-row gap-4 sm:justify-between">
                    <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                        <span>Radar sweep:</span>
                        <input
                            name="scanline"
                            type="checkbox"
                            %SCANLINE%
                            class="px-3 sm:px-1 accent-green-500">
                    </label>
                    <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                        <span>Aircraft Info:</span>
                        <input
                            name="infotext"
                            type="checkbox"
                            %INFOTEXT%
                            class="px-3 sm:px-1 accent-green-500">
                    </label>
                    <label class="flex flex-col sm:flex-row items-start sm:items-center gap-2">
                        <span>Directional Aircraft:</span>
                        <input
                            name="triangle"
                            type="checkbox"
                            %TRIANGLE%
                            class="px-3 sm:px-1 accent-green-500">
                    </label>
                </div>

                <div class="flex flex-col sm:flex-row gap-4 sm:gap-5">
                    <input
                        type="submit"
                        value="Save"
                        class="bg-green-500 text-black mt-4 px-4 py-3 text-lg sm:text-base sm:px-2 sm:py-0 self-start cursor-pointer">

                        <div id="result" class="mt-4 px-1 sm:px-10"></div>
                </div>
            </form>
        </fieldset>

        <script>
            document.getElementById('cfg').addEventListener('submit', function(e) {
                e.preventDefault();
                fetch(this.action, { method: 'POST', body: new FormData(this) })
                    .then(r => r.text())
                    .then(html => document.getElementById('result').innerHTML = html);
            });
        </script>
    </body>
</html>
)";

void ConfigServer::Begin(NvsSettings& settings)
{
    if (MDNS.begin("microradar")) MDNS.addService("http", "tcp", 80);
    else Log("[WARN] mDNS failed to start; use the IP address instead\n");

    server.on("/", HTTP_GET, [&settings](AsyncWebServerRequest* request) {
        request->send(200, "text/html", reinterpret_cast<const uint8_t*>(CONFIG_HTML), sizeof(CONFIG_HTML) - 1,
                      [&settings](const String& name) { return FillTemplate(settings, name); });
    });
    server.on("/save", HTTP_POST, [&settings](AsyncWebServerRequest* request) {
        Save(settings, request);
        request->send(200, "text/html", "Saved - restarting device...");
        restartRequested = true; // not here: the reply has not left yet
    });
    server.begin();
}

static String FillTemplate(NvsSettings& settings, const String& name)
{
    auto value = [&settings](const char* key) { return String(settings.Get(key).c_str()); };
    auto checked = [&settings](const char* key) { return String(settings.Get(key) == "false" ? "" : "checked"); };

    if (name == "LATITUDE") return value("latitude");
    if (name == "LONGITUDE") return value("longitude");
    if (name == "OPENSKY_ID") return value("opensky-id");
    if (name == "OPENSKY_SECRET") return settings.Get("opensky-secret").empty() ? String() : String("********");
    if (name == "SCANLINE") return checked("scanline");
    if (name == "INFOTEXT") return checked("infotext");
    if (name == "TRIANGLE") return checked("triangle");
    return String();
}

static void Save(NvsSettings& settings, AsyncWebServerRequest* request)
{
    const std::string oldHome = settings.Get("latitude") + "," + settings.Get("longitude");
    for (const char* key : { "latitude", "longitude", "opensky-id", "opensky-secret" }) {
        const AsyncWebParameter* param = request->getParam(key, true);
        if (!param) continue;
        const String& text = param->value();
        // The page only ever sees a masked secret; don't store the mask over the real one.
        if (strcmp(key, "opensky-secret") == 0 && text.indexOf('*') != -1) continue;
        // Storing an unchanged built-in ID would pin it, and a later credentials.json would be half used.
        if (settings.Get(key) == text.c_str()) continue;
        settings.Set(key, std::string(text.c_str()));
    }
    // Someone who just entered a location wants to see it.
    if (!settings.Get("latitude").empty() && !settings.Get("longitude").empty() &&
        oldHome != settings.Get("latitude") + "," + settings.Get("longitude"))
        settings.Set("airport", HOME_CODE);
    // Browsers omit unchecked boxes from the form.
    for (const char* key : { "scanline", "infotext", "triangle" })
        settings.Set(key, request->hasParam(key, true) ? "true" : "false");
}

void ConfigServer::RestartIfRequested()
{
    if (!restartRequested) return;
    delay(500); // let the reply reach the browser
    ESP.restart();
}
