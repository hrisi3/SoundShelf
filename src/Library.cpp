#include "Library.hpp"
#include "exceptions/LibraryExceptions.hpp"
#include "utils.hpp"
#include "User.hpp"
#include <algorithm>

void Library::ensureNoDuplicateSong(const AudioItem &song) const
{
    //за дубликат
    for(const auto &s : songs)
    {
        if(toLower(s->getTitle()) == toLower(song.getTitle()) &&
            toLower(s->getCreator()) == toLower(song.getCreator()))
        {
            throw DuplicateSongException("Song already exists");
        }
    }
}

void Library::ensureNoDuplicateUser(const User &user) const
{
    for(const auto &u : users)
    {
        if(toLower(u->getUserName()) == toLower(user.getUserName()))
            throw DuplicateUsernameException("Username already exists.");
    }
}

void Library::addSong(std::unique_ptr<AudioItem> song, const User &actor)
{
    if(!actor.canManageLibrary())
        throw InvalidOperationException("Regular User can't  add songs in library");
    ensureNoDuplicateSong(*song);
    songs.push_back(std::move(song));
}

void Library::removeSong(const std::string &title, const std::string &creator, const User &actor)
{
    if(!actor.canManageLibrary())
        throw InvalidOperationException("regular user can't remove songs from library");
    auto iter = std::find_if(songs.begin(), songs.end(), [&](const std::unique_ptr<AudioItem> &s)
                             { return toLower(s->getTitle()) == toLower(title) && toLower(s->getCreator()) == toLower(creator); });
    if(iter == songs.end())
        throw SongNotFoundException(title + " by " + creator + " not found");

    // ВАЖНО: плейлистите и ревютата пазят суров указател към песента.
    // Ако изтрием песента и не ги почистим, те ще сочат към освободена памет (dangling pointer)
    // и следващото им ползване е undefined behaviour (най-често crash).
    const AudioItem *doomed = iter->get();
    for(auto &u : users)
        for(const auto &p : u->getPlaylists())
            p->purgeTrack(doomed);
    reviews.removeAllFor(doomed);

    songs.erase(iter);
}

AudioItem *Library::findSong(const std::string &title, const std::string &creator) const
{
    auto iter = std::find_if(songs.begin(), songs.end(), [&](const std::unique_ptr<AudioItem> &s)
                             { return toLower(s->getTitle()) == toLower(title) && toLower(s->getCreator()) == toLower(creator); });
    return iter == songs.end() ? nullptr : iter->get();
    // iter сочи към unique_ptr<AudioItem>, трябва ->get(),за да извадиш суровия указател
}

std::vector<AudioItem *> Library::search(const std::string &query) const
{
    std::vector<AudioItem *> result{};
    for(const auto &s : songs)
    {
        if(s->matchesSearch(query))
            result.push_back(s.get());
    }
    return result;
}

std::vector<AudioItem *> Library::getAllItems() const
{
    std::vector<AudioItem *> result{};  // правя нов AudioItem**
    for(const auto &s : songs)      
    {
        result.push_back(s.get());        // вкарвам ги в резултата
    }
    return result;
}

void Library::addUser(std::unique_ptr<User> user,const User &actor)
{
    if(!actor.canManageUsers())
        throw InvalidOperationException("Only admin can add users");
    ensureNoDuplicateUser(*user);
    users.push_back(std::move(user));
}

void Library::removeUser(const std::string &username, const User &actor)
{
    if(!actor.canManageUsers())
        throw InvalidOperationException("Only admin can remove users");
    if(toLower(actor.getUserName()) == toLower(username))
        throw InvalidOperationException("You can't remove yourself");
    auto iter = std::find_if(users.begin(), users.end(), [&](const std::unique_ptr<User> &u)
                             { return toLower(u->getUserName()) == toLower(username); });
    if(iter == users.end())
        throw InvalidOperationException("User " + username + " not found");
    users.erase(iter);
}

User *Library::findUser(const std::string &username) const
{
    auto iter = std::find_if(users.begin(), users.end(), [&](const std::unique_ptr<User> &u)
                             { return toLower(u->getUserName()) == toLower(username); });

    return iter == users.end() ? nullptr : iter->get();
}

std::vector<User *> Library::getAllUsers() const
{
    std::vector<User *> result;
    for(const auto &u : users)
        result.push_back(u.get());
    return result;
}

int Library::indexOf(const AudioItem *song) const
{
    for(size_t i = 0; i < songs.size(); i++)
        if(songs[i].get() == song)
            return static_cast<int>(i);
    return -1;
}

void Library::refreshSmartPlaylists()
{
    const std::vector<AudioItem *> all = getAllItems();
    for(auto &u : users)
        for(const auto &p : u->getPlaylists())
            p->refresh(all); // ManualPlaylist::refresh не прави нищо, SmartPlaylist се преизчислява
}

void Library::restoreSong(std::unique_ptr<AudioItem> song)
{
    ensureNoDuplicateSong(*song);
    songs.push_back(std::move(song));
}

void Library::restoreUser(std::unique_ptr<User> user)
{
    ensureNoDuplicateUser(*user);
    users.push_back(std::move(user));
}

void Library::clear()
{
    reviews.clear(); // първо ревютата и плейлистите (те сочат към песните), после песните
    users.clear();
    songs.clear();
}
