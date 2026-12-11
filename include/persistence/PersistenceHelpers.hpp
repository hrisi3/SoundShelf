#ifndef PERSISTENCE_HELPERS_HPP
#define PERSISTENCE_HELPERS_HPP

#include <memory>
#include <string>
#include "User.hpp"
#include "Playlist.hpp"
#include "SmartPlaylist.hpp"

// Общи "преводачи" между обектите и техния запис - ползват ги и двата Storage-а,
// за да не повтаряме една и съща логика на две места.
namespace persistence
{
    // "ADMIN" / "REGULAR"
    std::string roleTag(const User &user);
    std::unique_ptr<User> makeUser(const std::string &roleTag, const std::string &username);

    // "MANUAL" / "SMART"
    std::string playlistTag(const Playlist &playlist);
    // nullptr ако плейлистът не е smart
    const SmartPlaylist *asSmart(const Playlist &playlist);
}

#endif
