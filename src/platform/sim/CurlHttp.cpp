#include "platform/sim/CurlHttp.h"

#include <curl/curl.h>

#include <cstdlib>
#include <strings.h>

static HttpResponse Send(const std::string& url, const std::string* body, const HttpHeaders& headers,
                         const BodySink& onBody);
static size_t OnBody(char* data, size_t size, size_t count, void* user);
static size_t OnHeader(char* data, size_t size, size_t count, void* user);

HttpResponse CurlHttp::Get(const std::string& url, const HttpHeaders& headers, const BodySink& onBody)
{
    return Send(url, nullptr, headers, onBody);
}

HttpResponse CurlHttp::Post(const std::string& url, const std::string& body, const HttpHeaders& headers)
{
    std::string reply;
    HttpResponse response =
        Send(url, &body, headers, [&reply](const char* data, size_t size) { reply.append(data, size); });
    response.body = std::move(reply);
    return response;
}

static HttpResponse Send(const std::string& url, const std::string* body, const HttpHeaders& headers,
                         const BodySink& onBody)
{
    HttpResponse response;
    CURL* curl = curl_easy_init();
    if (!curl) return response;

    curl_slist* list = nullptr;
    for (const auto& h : headers) list = curl_slist_append(list, (h.first + ": " + h.second).c_str());

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, OnBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &onBody);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, OnHeader);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response);
    if (body) curl_easy_setopt(curl, CURLOPT_COPYPOSTFIELDS, body->c_str());

    const CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK) {
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        response.status = int(status);
    } else {
        response.error = curl_easy_strerror(code);
    }
    curl_slist_free_all(list);
    curl_easy_cleanup(curl);
    return response;
}

static size_t OnBody(char* data, size_t size, size_t count, void* user)
{
    (*static_cast<const BodySink*>(user))(data, size * count);
    return size * count;
}

static size_t OnHeader(char* data, size_t size, size_t count, void* user)
{
    const std::string line(data, size * count);
    const std::string name = "X-Rate-Limit-Retry-After-Seconds:";
    if (strncasecmp(line.c_str(), name.c_str(), name.size()) == 0)
        static_cast<HttpResponse*>(user)->retryAfterSeconds = std::atol(line.c_str() + name.size());
    return size * count;
}
