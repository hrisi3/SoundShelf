// Тества цялото приложение "отвън": подаваме сценарий като текст (вместо клавиатура)
// и проверяваме отпечатаното и записаното. Две "стартирания" -> проверка, че данните оцеляват.
#include <cassert>
#include <filesystem>
#include <iostream>
#include <sstream>
#include "app/SoundShelfApp.hpp"
#include "persistence/TextFileStorage.hpp"
#include "AlbumTrack.hpp"

namespace
{
    // фалшив онлайн каталог - за да тестваме импорта без интернет
    class FakeCatalog : public MusicCatalog
    {
    public:
        std::vector<std::unique_ptr<AudioItem>> search(const std::string &term, int) override
        {
            lastTerm = term;
            std::vector<std::unique_ptr<AudioItem>> r;
            r.push_back(std::make_unique<AlbumTrack>("In the End", "Linkin Park", 216, Genre::ROCK, "Hybrid Theory", 8, 2000));
            r.push_back(std::make_unique<AlbumTrack>("Numb", "Linkin Park", 187, Genre::ROCK, "Meteora", 13, 2003));
            return r;
        }
        std::string name() const override { return "FakeCatalog"; }
        std::string lastTerm;
    };

    std::string session(Storage &storage, MusicCatalog *catalog, const std::string &script)
    {
        std::istringstream in(script);
        std::ostringstream out;
        SoundShelfApp app(storage, catalog, in, out);
        assert(app.run() == 0);
        return out.str();
    }

    bool contains(const std::string &text, const std::string &part)
    {
        return text.find(part) != std::string::npos;
    }
}

int main()
{
    const std::string dir = "test_app_data";
    std::filesystem::remove_all(dir);
    TextFileStorage storage(dir);
    FakeCatalog catalog;

    // --- стартиране 1: админ, песен, импорт, потребител
    std::string s1 = session(storage, &catalog,
        "boss\n"                    // първо стартиране -> име на админа
        "1\nboss\n"                 // log in
        "12\n1\nNumb\nLinkin Park\n187\n1\nMeteora\n13\n2003\n"   // add album track
        "12\n1\nnumb\nLINKIN PARK\n100\n1\nX\n1\n2000\n"           // дубликат -> Error
        "14\nlinkin\nall\n"         // import от каталога: In the End се добавя, Numb е дубликат
        "15\n2\nmaria\nn\n"         // add regular user
        "0\n0\n");                  // log out, exit
    assert(contains(s1, "Admin \"boss\" created"));
    assert(contains(s1, "Error: Song already exists"));
    assert(catalog.lastTerm == "linkin");
    assert(contains(s1, "Skipped \"Numb\" - already in the library"));
    assert(contains(s1, "Imported 1 song(s)"));
    assert(contains(s1, "User \"maria\" created"));
    std::cout << "session 1 (admin): OK\n";

    // --- стартиране 2: maria - плейлисти, ревю, без админски опции
    std::string s2 = session(storage, &catalog,
        "1\nghost\n"                // несъществуващ потребител
        "1\nmaria\n"
        "5\nFavs\n1\n"              // manual плейлист
        "6\n1\nend\n1\n"            // добави "In the End"
        "5\nRock\n2\n1\n1\n"        // smart: by genre -> Rock
        "6\n2\n\n1\n"               // добавяне в smart -> Error
        "9\nnumb\n1\n8\nsolid\n"    // ревю
        "0\n0\n");
    assert(contains(s2, "No such user"));
    assert(!contains(s2, "[admin]"));
    assert(contains(s2, "Added to \"Favs\""));
    assert(contains(s2, "Error: Cannot manually add tracks to smart playlist"));
    assert(contains(s2, "Average for \"Numb\" is now 8.0"));
    std::cout << "session 2 (regular user): OK\n";

    // --- стартиране 3: всичко е запазено; админ трие песен -> плейлистът се почиства
    std::string s3 = session(storage, nullptr,
        "1\nboss\n"
        "13\nin the end\n1\ny\n"    // remove song
        "0\n0\n");
    assert(contains(s3, "Removed \"In the End\""));

    Library check;
    storage.load(check);
    assert(check.getAllItems().size() == 1);
    User *maria = check.findUser("maria");
    assert(maria && maria->getPlaylists().size() == 2);
    assert(maria->getPlaylists()[0]->getTrackCount() == 0); // "Favs" вече е празен
    assert(maria->getPlaylists()[1]->getTrackCount() == 1); // smart "Rock" -> само Numb
    assert(check.getReviews().getAll().size() == 1);
    std::cout << "session 3 (persistence + cleanup): OK\n";

    // --- край на входа по средата на менюто не чупи нищо
    std::string s4 = session(storage, nullptr, "1\nboss\n3\n");
    assert(contains(s4, "Bye!"));
    std::cout << "end of input: OK\n";

    std::filesystem::remove_all(dir);
    std::cout << "\nAll app tests passed!\n";
    return 0;
}
