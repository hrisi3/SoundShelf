// Проверява, че изтриването на песен почиства плейлистите и ревютата,
// за да не остане висящ указател (dangling pointer) към освободена памет.
#include <iostream>
#include <cassert>
#include "Library.hpp"
#include "Admin.hpp"
#include "RegularUser.hpp"
#include "AlbumTrack.hpp"
#include "ManualPlaylist.hpp"
#include "SmartPlaylist.hpp"
#include "exceptions/LibraryExceptions.hpp"

int main()
{
    Library lib;
    Admin admin("admin");

    lib.addSong(std::make_unique<AlbumTrack>("Numb", "Linkin Park", 187, Genre::ROCK, "Meteora", 4, 2003), admin);
    lib.addSong(std::make_unique<AlbumTrack>("Hello", "Adele", 295, Genre::POP, "25", 1, 2015), admin);
    AudioItem *numb = lib.findSong("numb", "linkin park");
    AudioItem *hello = lib.findSong("hello", "adele");
    assert(lib.indexOf(numb) == 0 && lib.indexOf(hello) == 1);

    lib.addUser(std::make_unique<RegularUser>("maria"), admin);
    User *maria = lib.findUser("maria");

    auto road = std::make_unique<ManualPlaylist>("Road trip");
    road->addTrack(numb);
    road->addTrack(hello);
    road->addTrack(numb); // един и същ трак два пъти
    maria->addPlaylist(std::move(road));
    maria->addPlaylist(std::make_unique<SmartPlaylist>("Rock", SmartCriteria::BY_GENRE, Genre::ROCK));
    lib.refreshSmartPlaylists();
    assert(maria->getPlaylists()[1]->getTrackCount() == 1);

    lib.getReviews().addReview(numb, Review("maria", 9, "classic"));
    lib.getReviews().addReview(hello, Review("maria", 7, "nice"));

    lib.removeSong("Numb", "Linkin Park", admin);

    assert(maria->getPlaylists()[0]->getTrackCount() == 1);   // и двете копия са махнати
    assert(maria->getPlaylists()[0]->getTracks()[0] == hello);
    assert(maria->getPlaylists()[1]->getTrackCount() == 0);   // smart плейлистът също
    assert(lib.getReviews().getAll().size() == 1);             // ревюто на Numb е махнато
    assert(lib.indexOf(hello) == 0);
    std::cout << "removeSong cleans playlists and reviews: OK\n";

    // removeUser
    try { lib.removeUser("admin", admin); assert(false); }
    catch (const InvalidOperationException &) { std::cout << "removeUser(self): OK - caught\n"; }
    lib.removeUser("maria", admin);
    assert(lib.findUser("maria") == nullptr);
    std::cout << "removeUser: OK\n";

    std::cout << "\nAll cleanup tests passed!\n";
    return 0;
}
