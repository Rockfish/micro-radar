#include "platform/cyd/ArduinoHttp.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>

static HttpResponse Send(const char* method, const std::string& url, const std::string& body,
                         const HttpHeaders& headers, const BodySink& onBody);

// HTTPClient undoes the chunked encoding only when writing to a Stream, so present one.
class SinkStream : public Stream {
public:
    explicit SinkStream(const BodySink& sink) : sink(sink) {}
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t* data, size_t size) override
    {
        sink(reinterpret_cast<const char*>(data), size);
        return size;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }

private:
    const BodySink& sink;
};

HttpResponse ArduinoHttp::Get(const std::string& url, const HttpHeaders& headers, const BodySink& onBody)
{
    return Send("GET", url, "", headers, onBody);
}

HttpResponse ArduinoHttp::Post(const std::string& url, const std::string& body, const HttpHeaders& headers)
{
    std::string reply;
    HttpResponse response =
        Send("POST", url, body, headers, [&reply](const char* data, size_t size) { reply.append(data, size); });
    response.body = std::move(reply);
    return response;
}

static HttpResponse Send(const char* method, const std::string& url, const std::string& body,
                         const HttpHeaders& headers, const BodySink& onBody)
{
    HttpResponse response;
    NetworkClientSecure tls;
    // TODO: pin a CA. Traffic is encrypted, but the server's identity is not checked
    // (the original project behaves the same way).
    tls.setInsecure();

    ::HTTPClient http;
    http.setTimeout(10000);
    if (!http.begin(tls, url.c_str())) {
        response.error = "bad URL";
        return response;
    }
    const char* wanted[] = { "X-Rate-Limit-Retry-After-Seconds" };
    http.collectHeaders(wanted, 1);
    for (const auto& h : headers) http.addHeader(h.first.c_str(), h.second.c_str());

    const int code = http.sendRequest(method, String(body.c_str()));
    if (code > 0) {
        response.status = code;
        response.retryAfterSeconds = http.header(wanted[0]).toInt();
        SinkStream sink(onBody);
        const int written = http.writeToStream(&sink);
        if (written < 0) { // connection lost partway
            response.status = 0;
            response.error = ::HTTPClient::errorToString(written).c_str();
        }
    } else {
        response.error = ::HTTPClient::errorToString(code).c_str();
    }
    http.end();
    return response;
}
