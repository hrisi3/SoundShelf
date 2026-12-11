#ifndef SOUNDSHELF_APP_HPP
#define SOUNDSHELF_APP_HPP

#include <iostream>
#include <string>
#include <vector>
#include "Library.hpp"
#include "persistence/Storage.hpp"
#include "api/MusicCatalog.hpp"

// Конзолното приложение: менюта, четене на вход, извикване на Library.
// Вход/изход са std::istream/std::ostream, а не директно cin/cout -> в тестовете
// подаваме "сценарий" от низ и проверяваме какво е отпечатано.
class SoundShelfApp
{
public:
    // catalog може да е nullptr -> менюто за импорт от интернет просто не се показва
    SoundShelfApp(Storage &storage, MusicCatalog *catalog, std::istream &in, std::ostream &out);

    // главният цикъл; връща exit code за main()
    int run();

    const Library &getLibrary() const { return library; }

private:
    // --- екрани
    void firstRunSetup();
    bool loginScreen();     // false -> потребителят избра Exit
    void mainMenu();        // връща се при Log out

    // --- песни
    void browseSongs();
    void searchSongs();
    void playSong();
    void addSong();
    void removeSong();
    void importFromCatalog();

    // --- плейлисти
    void showPlaylists();
    void createPlaylist();
    void addToPlaylist();
    void removeFromPlaylist();
    void deletePlaylist();

    // --- ревюта, статистики, потребители
    void reviewSong();
    void showReviews();
    void showStatistics();
    void manageUsers();

    // --- помощни функции за вход
    std::string readLine(const std::string &prompt);
    std::string readText(const std::string &prompt, bool allowEmpty = false);
    int readInt(const std::string &prompt, int min, int max);
    double readPositive(const std::string &prompt);
    bool readYesNo(const std::string &prompt);
    Genre readGenre();

    AudioItem *pickSong(const std::string &purpose);
    Playlist *pickPlaylist(const std::string &purpose);
    void printSongs(const std::vector<AudioItem *> &songs);
    void requireAdmin(const std::string &what) const;
    void save();

    Library library;
    Storage &storage;
    MusicCatalog *catalog;
    std::istream &in;
    std::ostream &out;
    User *currentUser = nullptr;
};

#endif
