#include <filesystem>
#include "support/StorageRoundTrip.hpp"
#include "persistence/TextFileStorage.hpp"

int main()
{
    const std::string dir = "test_text_storage";
    std::filesystem::remove_all(dir);

    TextFileStorage storage(dir);
    runStorageRoundTrip(storage);

    // липсваща папка = празна библиотека, не грешка (първо стартиране)
    TextFileStorage empty("test_text_storage_missing");
    Library lib;
    empty.load(lib);
    assert(lib.getAllItems().empty());
    std::cout << "missing directory: OK (empty library)\n";

    std::filesystem::remove_all(dir);
    std::cout << "\nAll TextFileStorage tests passed!\n";
    return 0;
}
