// Общ тест за ВСЕКИ Storage: пълни библиотека, записва, зарежда в нова и сравнява.
// Ползва се от TestTextFileStorage и TestSqliteStorage - един и същ тест за двата,
// защото и двата трябва да изпълняват един и същ "договор" (интерфейса Storage).
#ifndef STORAGE_ROUND_TRIP_HPP
#define STORAGE_ROUND_TRIP_HPP

#include <cassert>
#include <iostream>
#include "Library.hpp"
#include "Admin.hpp"
#include "RegularUser.hpp"
#include "AlbumTrack.hpp"
#include "PodcastEpisode.hpp"
#include "ManualPlaylist.hpp"
#include "SmartPlaylist.hpp"
#include "persistence/Storage.hpp"

inline void runStorageRoundTrip(Storage &storage)
{
    Library original;
    auto adminOwned = std::make_unique<Admin>("admin");
    const Admin &admin = *adminOwned;
    original.restoreUser(std::move(adminOwned));
    original.addUser(std::make_unique<RegularUser>("maria"), admin);

    original.addSong(std::make_unique<AlbumTrack>("Numb", "Linkin Park", 187, Genre::ROCK, "Meteora", 4, 2003), admin);
    original.addSong(std::make_unique<AlbumTrack>("Bohemian Rhapsody", "Queen", 355, Genre::ROCK, "A Night at the Opera", 11, 1975), admin);
    original.addSong(std::make_unique<PodcastEpisode>("Is it worth it?", "Hristina", 400, Genre::OTHER, "FMI sucks", 156, Date(10, 7, 2026)), admin);

    AudioItem *numb = original.findSong("Numb", "Linkin Park");
    AudioItem *queen = original.findSong("Bohemian Rhapsody", "Queen");
    AudioItem *pod = original.findSong("Is it worth it?", "Hristina");

    User *maria = original.findUser("maria");
    auto road = std::make_unique<ManualPlaylist>("Road trip");
    road->addTrack(queen);
    road->addTrack(numb);
    maria->addPlaylist(std::move(road));
    maria->addPlaylist(std::make_unique<SmartPlaylist>("Only Queen", SmartCriteria::BY_ARTIST, Genre::OTHER, "Queen", 5));
    maria->addPlaylist(std::make_unique<ManualPlaylist>("Empty one"));
    original.refreshSmartPlaylists();

    original.getReviews().addReview(numb, Review("maria", 9, "classic, text with spaces"));
    original.getReviews().addReview(numb, Review("admin", 6, ""));
    original.getReviews().addReview(pod, Review("maria", 10, "best podcast"));

    storage.save(original);
    std::cout << "save: OK (" << storage.describe() << ")\n";

    Library loaded;
    storage.load(loaded);

    // песни - в същия ред и със същите данни
    auto a = original.getAllItems(), b = loaded.getAllItems();
    assert(a.size() == b.size());
    for (size_t i = 0; i < a.size(); i++)
    {
        assert(a[i]->getInfo() == b[i]->getInfo());
        assert(a[i]->getTypeLabel() == b[i]->getTypeLabel());
        assert(a[i]->getGenre() == b[i]->getGenre());
        assert(a[i]->getDuration() == b[i]->getDuration());
    }
    std::cout << "songs: OK (" << b.size() << ")\n";

    // потребители и роли
    assert(loaded.getAllUsers().size() == 2);
    assert(loaded.findUser("admin")->canManageUsers());
    assert(!loaded.findUser("maria")->canManageLibrary());
    std::cout << "users + roles: OK\n";

    // плейлисти - сочат към НОВИТЕ обекти, в същия ред
    const auto &pls = loaded.findUser("maria")->getPlaylists();
    assert(pls.size() == 3);
    assert(pls[0]->getTypeLabel() == "Manual Playlist" && pls[0]->getName() == "Road trip");
    assert(pls[0]->getTrackCount() == 2);
    assert(pls[0]->getTracks()[0] == loaded.findSong("Bohemian Rhapsody", "Queen"));
    assert(pls[0]->getTracks()[1] == loaded.findSong("Numb", "Linkin Park"));
    assert(pls[1]->getTypeLabel() == "Smart Playlist" && pls[1]->getTrackCount() == 1);
    assert(pls[2]->getTrackCount() == 0);
    std::cout << "playlists: OK\n";

    // ревюта
    AudioItem *newNumb = loaded.findSong("Numb", "Linkin Park");
    const auto &numbReviews = loaded.getReviews().getReviews(newNumb);
    assert(numbReviews.size() == 2);
    assert(numbReviews[0].getText() == "classic, text with spaces");
    assert(numbReviews[1].getText().empty());
    assert(loaded.getReviews().getAverageRating(newNumb) == 7.5);
    assert(loaded.getReviews().getReviews(loaded.findSong("Is it worth it?", "Hristina")).size() == 1);
    std::cout << "reviews: OK\n";

    // повторно зареждане в същата библиотека не дублира нищо
    storage.load(loaded);
    assert(loaded.getAllItems().size() == 3 && loaded.getAllUsers().size() == 2);
    std::cout << "reload: OK\n";
}

#endif
