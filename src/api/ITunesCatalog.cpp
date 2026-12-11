#include "api/ITunesCatalog.hpp"
#include "AlbumTrack.hpp"
#include "exceptions/LibraryExceptions.hpp"
#include "utils.hpp"
#include "nlohmann/json.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>

using json = nlohmann::json;

namespace
{
    // '|' е разделител в текстовите файлове (Version 2) -> заменяме го
    std::string clean(std::string text)
    {
        std::replace(text.begin(), text.end(), '|', '/');
        std::replace(text.begin(), text.end(), '\n', ' ');
        return trim(text);
    }
}

ITunesCatalog::ITunesCatalog(std::unique_ptr<HttpClient> http)
    : http(std::move(http))
{
}

std::unique_ptr<MusicCatalog> ITunesCatalog::createDefault()
{
    auto http = makeDefaultHttpClient();
    if (!http)
        return nullptr;
    return std::make_unique<ITunesCatalog>(std::move(http));
}

std::string ITunesCatalog::urlEncode(const std::string &text)
{
    // в URL не може да има интервали и специални символи -> "%XX" (байтовете на UTF-8)
    std::string result;
    for (unsigned char c : text)
    {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            result += static_cast<char>(c);
        else if (c == ' ')
            result += '+';
        else
        {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            result += buf;
        }
    }
    return result;
}

std::string ITunesCatalog::buildSearchUrl(const std::string &term, int limit)
{
    return "https://itunes.apple.com/search?term=" + urlEncode(term) +
           "&media=music&entity=song&limit=" + std::to_string(std::clamp(limit, 1, 50));
}

Genre ITunesCatalog::mapGenre(const std::string &itunesGenre)
{
    const std::string g = toLower(itunesGenre);
    auto has = [&](const char *word) { return g.find(word) != std::string::npos; };

    if (has("metal"))
        return Genre::METAL;
    if (has("hip-hop") || has("hip hop") || has("rap"))
        return Genre::HIPHOP;
    if (has("rock") || has("alternative") || has("punk"))
        return Genre::ROCK;
    if (has("jazz"))
        return Genre::JAZZ;
    if (has("classical") || has("opera"))
        return Genre::CLASSICAL;
    if (has("electronic") || has("dance") || has("house") || has("techno"))
        return Genre::ELECTRONIC;
    if (has("pop"))
        return Genre::POP;
    return Genre::OTHER;
}

std::vector<std::unique_ptr<AudioItem>> ITunesCatalog::parseResponse(const std::string &text)
{
    std::vector<std::unique_ptr<AudioItem>> songs;

    json doc = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (doc.is_discarded() || !doc.contains("results") || !doc["results"].is_array())
        throw LibraryException("Unexpected answer from iTunes");

    for (const json &r : doc["results"])
    {
        // .value("ключ", стойност_по_подразбиране) -> не гърми, ако полето липсва
        if (r.value("kind", "") != "song")
            continue;
        const std::string title = clean(r.value("trackName", ""));
        const std::string artist = clean(r.value("artistName", ""));
        const double millis = r.value("trackTimeMillis", 0.0);
        if (title.empty() || artist.empty() || millis <= 0)
            continue; // непълен запис -> пропускаме

        std::string album = clean(r.value("collectionName", ""));
        if (album.empty())
            album = "Single";

        // "2003-03-25T08:00:00Z" -> 2003
        int year = 2000;
        const std::string date = r.value("releaseDate", "");
        if (date.size() >= 4 && std::all_of(date.begin(), date.begin() + 4, ::isdigit))
            year = std::stoi(date.substr(0, 4));

        songs.push_back(std::make_unique<AlbumTrack>(
            title, artist, millis / 1000.0, mapGenre(r.value("primaryGenreName", "")),
            album, std::max(1, r.value("trackNumber", 1)), year));
    }
    return songs;
}

std::vector<std::unique_ptr<AudioItem>> ITunesCatalog::search(const std::string &term, int limit)
{
    return parseResponse(http->get(buildSearchUrl(term, limit)));
}
