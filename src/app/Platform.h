#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// Everything the app needs from its host besides a display. The display needs no interface of
// ours: lgfx::LovyanGFX is already the common base of the real panel, the SDL window and sprites.

struct HttpResponse {
    int status = 0;             // 0 = no response (DNS, TLS, timeout), or it broke off midway
    std::string body;           // POST only; GET streams it
    std::string error;
    long retryAfterSeconds = 0; // from OpenSky's X-Rate-Limit-Retry-After-Seconds

    bool Ok() const { return status >= 200 && status < 300; }
};

using HttpHeaders = std::vector<std::pair<std::string, std::string>>;
using BodySink = std::function<void(const char* data, size_t size)>;

// Called from the fetch thread, never the drawing thread.
class HttpClient {
public:
    virtual ~HttpClient() = default;
    // The body arrives in pieces: replies can be larger than the ESP32's biggest free block.
    virtual HttpResponse Get(const std::string& url, const HttpHeaders& headers, const BodySink& onBody) = 0;
    virtual HttpResponse Post(const std::string& url, const std::string& body, const HttpHeaders& headers) = 0;
};

class Settings {
public:
    virtual ~Settings() = default;
    virtual std::string Get(const char* key) = 0; // "" when unset
    virtual void Set(const char* key, const std::string& value) = 0;
};

struct Touch {
    bool down = false;
    int x = 0;
    int y = 0;
};

// printf-style; goes to the serial port on the device and stderr in the simulator.
void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
