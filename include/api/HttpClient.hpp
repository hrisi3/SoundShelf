#ifndef HTTP_CLIENT_HPP
#define HTTP_CLIENT_HPP

#include <memory>
#include <string>

// Минимален HTTP клиент: прави GET заявка и връща тялото на отговора като текст.
// Различните операционни системи имат различни инструменти за това, затова интерфейс:
//   Windows -> WinHttpClient (WinHTTP, вграден в Windows)
//   Linux/macOS -> CurlHttpClient (libcurl)
class HttpClient
{
public:
    virtual ~HttpClient() = default;
    // хвърля std::runtime_error при мрежова грешка или HTTP статус != 200
    virtual std::string get(const std::string &url) = 0;
};

// подходящият клиент за текущата платформа или nullptr, ако проектът е компилиран без такъв
std::unique_ptr<HttpClient> makeDefaultHttpClient();

#endif
