#ifndef MUSIC_CATALOG_HPP
#define MUSIC_CATALOG_HPP

#include <memory>
#include <string>
#include <vector>
#include "AudioItem.hpp"

// Външен източник на песни (Version 4). Менюто познава само този интерфейс,
// а конкретната реализация (ITunesCatalog) говори с истинско уеб API.
class MusicCatalog
{
public:
    virtual ~MusicCatalog() = default;
    virtual std::vector<std::unique_ptr<AudioItem>> search(const std::string &term, int limit) = 0;
    virtual std::string name() const = 0;
};

#endif
