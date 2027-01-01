#include "app/FetchWorker.h"

void FetchWorker::Start()
{
    thread = std::thread([this] { Run(); });
}

void FetchWorker::Run()
{
    std::unique_lock<std::mutex> lock(mutex);
    while (true) {
        changed.wait(lock, [this] { return stopping || pending; });
        if (stopping) return;
        const Request request = std::move(*pending);
        pending.reset();
        working = true;

        lock.unlock();
        Reply next{ client.Fetch(request.config, request.nowMs), request.generation, request.nowMs,
                    request.config.rangeNm };
        lock.lock();

        reply = std::move(next);
        working = false;
        changed.notify_all();
    }
}

void FetchWorker::Submit(Request request)
{
    std::lock_guard<std::mutex> lock(mutex);
    pending = std::move(request);
    changed.notify_all();
}

std::optional<FetchWorker::Reply> FetchWorker::Take()
{
    std::lock_guard<std::mutex> lock(mutex);
    std::optional<Reply> taken = std::move(reply);
    reply.reset();
    return taken;
}

bool FetchWorker::Busy()
{
    std::lock_guard<std::mutex> lock(mutex);
    return working || pending;
}

void FetchWorker::WaitUntilIdle()
{
    std::unique_lock<std::mutex> lock(mutex);
    changed.wait(lock, [this] { return !working && !pending; });
}

FetchWorker::~FetchWorker()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
        changed.notify_all();
    }
    if (thread.joinable()) thread.join();
}
