#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

#include "app/OpenSkyClient.h"
#include "app/RadarConfig.h"

// Runs OpenSky requests on a second thread so the radar keeps moving. std::thread is a FreeRTOS
// task on the ESP32; the host sets its stack size (see platform/cyd/main.cpp).
class FetchWorker {
public:
    struct Request {
        RadarConfig config;
        uint32_t nowMs = 0;
        uint32_t generation = 0; // echoed in the reply, so the caller can spot an outdated one
    };
    struct Reply {
        OpenSkyClient::Result result;
        uint32_t generation = 0;
        uint32_t requestedMs = 0;
        int rangeNm = 0;
    };

    explicit FetchWorker(HttpClient& http) : client(http) {}
    ~FetchWorker();

    void Start();
    void Submit(Request request); // replaces a request that has not started yet
    std::optional<Reply> Take();
    bool Busy();
    void WaitUntilIdle();         // for tests and screenshots

private:
    OpenSkyClient client; // touched only by the thread
    std::thread thread;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Request> pending;
    std::optional<Reply> reply;
    bool working = false;
    bool stopping = false;

    void Run();
};
