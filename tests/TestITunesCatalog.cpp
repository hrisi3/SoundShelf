// Тества превръщането на отговора от iTunes в обекти - без интернет:
// подаваме записан JSON и фалшив HTTP клиент.
#include <cassert>
#include <iostream>
#include "api/ITunesCatalog.hpp"
#include "exceptions/LibraryExceptions.hpp"

namespace
{
    // съкратен, но реален по форма отговор на
    // https://itunes.apple.com/search?term=linkin+park&media=music&entity=song&limit=3
    const char *SAMPLE = R"JSON({
      "resultCount": 4,
      "results": [
        {"wrapperType":"track","kind":"song","artistName":"Linkin Park","collectionName":"Meteora",
         "trackName":"Numb","trackTimeMillis":185587,"trackNumber":13,
         "releaseDate":"2003-03-25T12:00:00Z","primaryGenreName":"Alternative"},
        {"wrapperType":"track","kind":"song","artistName":"Linkin Park","collectionName":"Hybrid Theory",
         "trackName":"In the End | Live","trackTimeMillis":216880,"trackNumber":8,
         "releaseDate":"2000-10-24T07:00:00Z","primaryGenreName":"Hard Rock"},
        {"wrapperType":"track","kind":"music-video","artistName":"Linkin Park",
         "trackName":"Numb (Official Video)","trackTimeMillis":187000},
        {"wrapperType":"track","kind":"song","artistName":"Broken Entry","trackName":""}
      ]
    })JSON";

    class FakeHttp : public HttpClient
    {
    public:
        std::string get(const std::string &url) override
        {
            lastUrl = url;
            return SAMPLE;
        }
        std::string lastUrl;
    };
}

int main()
{
    // URL
    assert(ITunesCatalog::urlEncode("AC/DC & Queen") == "AC%2FDC+%26+Queen");
    assert(ITunesCatalog::buildSearchUrl("linkin park", 5) ==
           "https://itunes.apple.com/search?term=linkin+park&media=music&entity=song&limit=5");
    std::cout << "URL building: OK\n";

    // жанрове
    assert(ITunesCatalog::mapGenre("Hip-Hop/Rap") == Genre::HIPHOP);
    assert(ITunesCatalog::mapGenre("Heavy Metal") == Genre::METAL);
    assert(ITunesCatalog::mapGenre("Alternative") == Genre::ROCK);
    assert(ITunesCatalog::mapGenre("K-Pop") == Genre::POP);
    assert(ITunesCatalog::mapGenre("Soundtrack") == Genre::OTHER);
    std::cout << "genre mapping: OK\n";

    // парсване: видеото и непълният запис се пропускат
    auto songs = ITunesCatalog::parseResponse(SAMPLE);
    assert(songs.size() == 2);
    assert(songs[0]->getTitle() == "Numb" && songs[0]->getCreator() == "Linkin Park");
    assert(songs[0]->getGenre() == Genre::ROCK);
    assert(songs[0]->getDuration() > 185.5 && songs[0]->getDuration() < 185.6);
    assert(songs[0]->getInfo() == "Numb - Linkin Park (Album: Meteora, Track #13, 2003)");
    assert(songs[1]->getTitle() == "In the End / Live"); // '|' е заменен
    std::cout << "parseResponse: OK (" << songs.size() << " songs)\n";

    // лош отговор
    try { ITunesCatalog::parseResponse("<html>not json</html>"); assert(false); }
    catch (const LibraryException &) { std::cout << "bad response: OK - caught\n"; }

    // целият път през search() с фалшив HTTP клиент
    auto http = std::make_unique<FakeHttp>();
    FakeHttp *spy = http.get();
    ITunesCatalog catalog(std::move(http));
    auto found = catalog.search("linkin park", 3);
    assert(found.size() == 2);
    assert(spy->lastUrl.find("term=linkin+park") != std::string::npos);
    std::cout << "search() through HttpClient: OK\n";

    std::cout << "\nAll iTunes tests passed!\n";
    return 0;
}
