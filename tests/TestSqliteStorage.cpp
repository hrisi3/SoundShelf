#include <filesystem>
#include "support/StorageRoundTrip.hpp"
#include "persistence/SqliteStorage.hpp"
#include "exceptions/LibraryExceptions.hpp"

int main()
{
    const std::string path = "test_storage.db";
    std::filesystem::remove(path);

    {
        SqliteStorage storage(path);
        runStorageRoundTrip(storage);
    }

    // SQL injection: "опасно" заглавие се записва като обикновен текст
    {
        SqliteStorage storage(path);
        Library lib;
        storage.load(lib);
        Admin admin("admin");
        const std::string evil = "x', 0); DROP TABLE songs; --";
        lib.addSong(std::make_unique<AlbumTrack>(evil, "Hacker", 1, Genre::OTHER, "a'b\"c", 1, 2000), admin);
        storage.save(lib);

        Library again;
        storage.load(again);
        assert(again.getAllItems().size() == 4);
        assert(again.findSong(evil, "Hacker") != nullptr);
        std::cout << "SQL injection attempt stored as plain text: OK\n";
    }

    // базата пази данните между "стартирания" (нов обект = нова връзка)
    {
        SqliteStorage storage(path);
        Library lib;
        storage.load(lib);
        assert(lib.getAllItems().size() == 4);
        std::cout << "reopen database: OK\n";
    }

    std::filesystem::remove(path);
    std::cout << "\nAll SqliteStorage tests passed!\n";
    return 0;
}
