#ifndef ITUNES_CATALOG_HPP
#define ITUNES_CATALOG_HPP

#include "api/MusicCatalog.hpp"
#include "api/HttpClient.hpp"

// Version 4: търсене на истински песни чрез публичното iTunes Search API
// (безплатно, без регистрация и без API ключ):
//   GET https://itunes.apple.com/search?term=linkin+park&media=music&entity=song&limit=10
// Отговорът е JSON, който превръщаме в AlbumTrack обекти.
class ITunesCatalog : public MusicCatalog
{
public:
    explicit ITunesCatalog(std::unique_ptr<HttpClient> http);

    // каталог с HTTP клиента по подразбиране за платформата, или nullptr ако няма такъв
    static std::unique_ptr<MusicCatalog> createDefault();

    std::vector<std::unique_ptr<AudioItem>> search(const std::string &term, int limit) override;
    std::string name() const override { return "iTunes"; }

    // отделени като static, за да се тестват БЕЗ интернет
    static std::string buildSearchUrl(const std::string &term, int limit);
    static std::vector<std::unique_ptr<AudioItem>> parseResponse(const std::string &json);
    static Genre mapGenre(const std::string &itunesGenre);
    static std::string urlEncode(const std::string &text);

private:
    std::unique_ptr<HttpClient> http;
};

#endif
