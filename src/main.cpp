/*
  SoundShelf - конзолна музикална библиотека

  Компилиране (от корена на проекта):
      cmake -S . -B build
      cmake --build build
  Стартиране:
      build/soundshelf                       SQLite база в data/soundshelf.db (по подразбиране)
      build/soundshelf --storage text        текстови файлове в data/ (Version 2)
      build/soundshelf --data mydata         друга папка за данните
      build/soundshelf --offline             без онлайн търсене на песни
*/

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include "app/SoundShelfApp.hpp"
#include "persistence/SqliteStorage.hpp"
#include "persistence/TextFileStorage.hpp"
#include "api/ITunesCatalog.hpp"
#include "Library.hpp"

namespace
{
    void printUsage()
    {
        std::cout << "Usage: soundshelf [--storage sqlite|text] [--data DIR] [--offline]\n";
    }
}

int main(int argc, char *argv[])
{
    std::string dataDir = "data";
    std::string storageKind = "sqlite";
    bool offline = false;

    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];
        if (arg == "--data" && i + 1 < argc)
            dataDir = argv[++i];
        else if (arg == "--storage" && i + 1 < argc)
            storageKind = argv[++i];
        else if (arg == "--offline")
            offline = true;
        else if (arg == "--help" || arg == "-h")
        {
            printUsage();
            return 0;
        }
        else
        {
            printUsage();
            return 1;
        }
    }

    try
    {
        // Кой Storage ще ползваме се решава ТУК, веднъж. Нататък приложението вижда само Storage&.
        std::unique_ptr<Storage> storage;
        if (storageKind == "text")
            storage = std::make_unique<TextFileStorage>(dataDir);
        else if (storageKind == "sqlite")
        {
            const std::string dbPath = (std::filesystem::path(dataDir) / "soundshelf.db").string();
            const bool freshDatabase = !std::filesystem::exists(dbPath);
            storage = std::make_unique<SqliteStorage>(dbPath);

            // миграция: ако има данни от Version 2 (текстови файлове), а базата е нова -> пренасяме ги
            if (freshDatabase && std::filesystem::exists(std::filesystem::path(dataDir) / "users.txt"))
            {
                Library old;
                TextFileStorage(dataDir).load(old);
                storage->save(old);
                std::cout << "Moved your existing text-file data into " << dbPath << ".\n";
            }
        }
        else
        {
            printUsage();
            return 1;
        }

        // онлайн каталогът е наличен само ако има HTTP клиент за тази платформа
        std::unique_ptr<MusicCatalog> catalog;
        if (!offline)
            catalog = ITunesCatalog::createDefault(); // nullptr, ако няма как да правим HTTP заявки

        SoundShelfApp app(*storage, catalog.get(), std::cin, std::cout);
        return app.run();
    }
    catch (const std::exception &e)
    {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
