#ifndef CURL_HTTP_CLIENT_HPP
#define CURL_HTTP_CLIENT_HPP

#include "api/HttpClient.hpp"

class CurlHttpClient : public HttpClient
{
public:
    std::string get(const std::string &url) override;
};

#endif
