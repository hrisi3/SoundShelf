#ifndef TEXT_FILE_STORAGE_HPP
#define TEXT_FILE_STORAGE_HPP

#include "persistence/Storage.hpp"

// Version 2: всичко се пази в обикновени текстови файлове в една папка:
//   songs.txt      - песните (формата от LibraryFileIO)
//   users.txt      - ROLE|username
//   playlists.txt  - MANUAL|owner|name|count|id,id,...   или   SMART|owner|name|criteria|genre|artist|limit
//   reviews.txt    - songId|username|rating|text
// Песните се реферират по ID = позицията им в songs.txt (виж Notion -> File Handling).
class TextFileStorage : public Storage
{
public:
    explicit TextFileStorage(std::string directory);

    void save(const Library &library) override;
    void load(Library &library) override;
    std::string describe() const override;

private:
    std::string pathOf(const std::string &fileName) const;

    void saveUsers(const Library &library) const;
    void savePlaylists(const Library &library) const;
    void saveReviews(const Library &library) const;

    void loadUsers(Library &library) const;
    void loadPlaylists(Library &library) const;
    void loadReviews(Library &library) const;

    std::string directory;
};

#endif
