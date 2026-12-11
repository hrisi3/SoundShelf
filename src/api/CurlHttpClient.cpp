#ifdef SOUNDSHELF_HAS_CURL
#include "api/CurlHttpClient.hpp"
#include <curl/curl.h>
#include <memory>
#include <stdexcept>

namespace
{
    // libcurl е C библиотека: подава ни данните на парчета чрез callback функция
    size_t appendToString(char *data, size_t size, size_t count, void *userData)
    {
        static_cast<std::string *>(userData)->append(data, size * count);
        return size * count;
    }
}

std::string CurlHttpClient::get(const std::string &url)
{
    // unique_ptr със собствен "deleter" -> curl_easy_cleanup се вика автоматично (RAII)
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    if (!curl)
        throw std::runtime_error("curl_easy_init failed");

    std::string body;
    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, appendToString);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, "SoundShelf/4.0");

    CURLcode rc = curl_easy_perform(curl.get());
    if (rc != CURLE_OK)
        throw std::runtime_error(curl_easy_strerror(rc));

    long status = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &status);
    if (status != 200)
        throw std::runtime_error("HTTP status " + std::to_string(status));
    return body;
}
#endif
