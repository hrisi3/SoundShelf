/*
  SoundShelf - конзолна музикална библиотека

  Компилиране (от корена на проекта):
      cmake -S . -B build
      cmake --build build
  Стартиране:
      build/soundshelf                    (данните са в папка data/)
      build/soundshelf --data mydata      (друга папка)
*/

#include <iostream>
#include <string>
#include "app/SoundShelfApp.hpp"
#include "persistence/TextFileStorage.hpp"

int main(int argc, char *argv[])
{
    std::string dataDir = "data";

    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];
        if (arg == "--data" && i + 1 < argc)
            dataDir = argv[++i];
        else
        {
            std::cout << "Usage: soundshelf [--data DIR]\n";
            return arg == "--help" ? 0 : 1;
        }
    }

    TextFileStorage storage(dataDir);
    SoundShelfApp app(storage, nullptr, std::cin, std::cout);
    return app.run();
}
