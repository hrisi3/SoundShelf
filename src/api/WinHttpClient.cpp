#ifdef SOUNDSHELF_HAS_WINHTTP
#include "api/WinHttpClient.hpp"
#include <windows.h>
#include <winhttp.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    // WinHTTP работи с "широки" (UTF-16) низове, а ние - с UTF-8
    std::wstring toWide(const std::string &utf8)
    {
        int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
        std::wstring wide(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wide[0], len);
        wide.resize(len - 1); // без крайната '\0'
        return wide;
    }

    std::runtime_error winError(const std::string &what)
    {
        return std::runtime_error(what + " failed (Windows error " + std::to_string(GetLastError()) + ")");
    }

    // RAII за HINTERNET манипулаторите
    struct Handle
    {
        HINTERNET h = nullptr;
        explicit Handle(HINTERNET handle) : h(handle) {}
        ~Handle()
        {
            if (h)
                WinHttpCloseHandle(h);
        }
        Handle(const Handle &) = delete;
        Handle &operator=(const Handle &) = delete;
    };
}

std::string WinHttpClient::get(const std::string &url)
{
    std::wstring wurl = toWide(url);

    // разделяме URL-а на части: хост, порт, път
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    wchar_t host[256], path[2048];
    parts.lpszHostName = host;
    parts.dwHostNameLength = 256;
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = 2048;
    wchar_t extra[2048];
    parts.lpszExtraInfo = extra; // "?term=..."
    parts.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &parts))
        throw winError("WinHttpCrackUrl");
    std::wstring target = std::wstring(path, parts.dwUrlPathLength) + std::wstring(extra, parts.dwExtraInfoLength);

    Handle session(WinHttpOpen(L"SoundShelf/4.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.h)
        throw winError("WinHttpOpen");
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 15000);

    Handle connection(WinHttpConnect(session.h, std::wstring(host, parts.dwHostNameLength).c_str(), parts.nPort, 0));
    if (!connection.h)
        throw winError("WinHttpConnect");

    DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    Handle request(WinHttpOpenRequest(connection.h, L"GET", target.c_str(), nullptr,
                                      WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (!request.h)
        throw winError("WinHttpOpenRequest");

    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr))
        throw winError("HTTP request");

    DWORD status = 0, size = sizeof(status);
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status != 200)
        throw std::runtime_error("HTTP status " + std::to_string(status));

    // четем тялото на парчета, докато има налични данни
    std::string body;
    DWORD available = 0;
    while (WinHttpQueryDataAvailable(request.h, &available) && available > 0)
    {
        std::vector<char> buffer(available);
        DWORD read = 0;
        if (!WinHttpReadData(request.h, buffer.data(), available, &read))
            throw winError("WinHttpReadData");
        body.append(buffer.data(), read);
    }
    return body;
}
#endif
