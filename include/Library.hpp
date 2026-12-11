#ifndef LIBRARY_HPP
#define LIBRARY_HPP

#include <vector>
#include <memory>
#include "AudioItem.hpp"
#include "User.hpp"
#include "ReviewManager.hpp"


class Library
{
public:
    void addSong(std::unique_ptr<AudioItem> song, const User &actor);
    void removeSong(const std::string &title, const std::string &creator, const User &actor);

    AudioItem *findSong(const std::string &title, const std::string &creator) const;
    std::vector<AudioItem *> search(const std::string &query) const;
    std::vector<AudioItem *> getAllItems() const;

    void addUser(std::unique_ptr<User> user,const User& actor);
    void removeUser(const std::string &username, const User &actor);
    User *findUser(const std::string &username) const;
    std::vector<User *> getAllUsers() const;

    ReviewManager &getReviews() { return reviews; }
    const ReviewManager &getReviews() const { return reviews; }

    // позицията на песента във вектора = нейното ID във файла / базата (-1 ако я няма)
    int indexOf(const AudioItem *song) const;

    // преизчислява smart плейлистите на всички потребители (напр. след добавяне/изтриване на песен)
    void refreshSmartPlaylists();

    // --- само за persistence: зареждане без проверка за права (няма "actor" при стартиране) ---
    void restoreSong(std::unique_ptr<AudioItem> song);
    void restoreUser(std::unique_ptr<User> user);
    void clear();

private:
    void ensureNoDuplicateSong(const AudioItem &song) const;
    void ensureNoDuplicateUser(const User &user) const;

    std::vector<std::unique_ptr<AudioItem>> songs;
    std::vector<std::unique_ptr<User>> users;
    ReviewManager reviews; // ревютата са част от библиотеката - живеят и умират с песните
};

#endif
