#pragma once

#include "app/Platform.h"

class ArduinoHttp : public HttpClient {
public:
    HttpResponse Get(const std::string& url, const HttpHeaders& headers, const BodySink& onBody) override;
    HttpResponse Post(const std::string& url, const std::string& body, const HttpHeaders& headers) override;
};
