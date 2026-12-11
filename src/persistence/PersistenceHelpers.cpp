#include "persistence/PersistenceHelpers.hpp"
#include "Admin.hpp"
#include "RegularUser.hpp"
#include "exceptions/LibraryExceptions.hpp"

namespace persistence
{
    std::string roleTag(const User &user)
    {
        // dynamic_cast връща nullptr, ако реалният тип НЕ е Admin -> проверка на типа по време на изпълнение
        return dynamic_cast<const Admin *>(&user) ? "ADMIN" : "REGULAR";
    }

    std::unique_ptr<User> makeUser(const std::string &tag, const std::string &username)
    {
        // фабрика: от текст решаваме КОЙ клас да създадем (като parseAudioItem при песните)
        if (tag == "ADMIN")
            return std::make_unique<Admin>(username);
        if (tag == "REGULAR")
            return std::make_unique<RegularUser>(username);
        throw LibraryException("Unknown user role in storage: " + tag);
    }

    const SmartPlaylist *asSmart(const Playlist &playlist)
    {
        return dynamic_cast<const SmartPlaylist *>(&playlist);
    }

    std::string playlistTag(const Playlist &playlist)
    {
        return asSmart(playlist) ? "SMART" : "MANUAL";
    }
}
