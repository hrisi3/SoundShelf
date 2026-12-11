#ifndef WIN_HTTP_CLIENT_HPP
#define WIN_HTTP_CLIENT_HPP

#include "api/HttpClient.hpp"

class WinHttpClient : public HttpClient
{
public:
    std::string get(const std::string &url) override;
};

#endif
