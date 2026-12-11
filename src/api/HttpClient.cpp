#include "api/HttpClient.hpp"

// Кой клиент е наличен решава CMake (виж CMakeLists.txt) чрез тези макроси.
#if defined(SOUNDSHELF_HAS_WINHTTP)
#include "api/WinHttpClient.hpp"
std::unique_ptr<HttpClient> makeDefaultHttpClient() { return std::make_unique<WinHttpClient>(); }
#elif defined(SOUNDSHELF_HAS_CURL)
#include "api/CurlHttpClient.hpp"
std::unique_ptr<HttpClient> makeDefaultHttpClient() { return std::make_unique<CurlHttpClient>(); }
#else
std::unique_ptr<HttpClient> makeDefaultHttpClient() { return nullptr; }
#endif
