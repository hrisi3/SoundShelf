#include "app/SoundShelfApp.hpp"
#include "Admin.hpp"
#include "RegularUser.hpp"
#include "AlbumTrack.hpp"
#include "PodcastEpisode.hpp"
#include "ManualPlaylist.hpp"
#include "SmartPlaylist.hpp"
#include "LibraryStatistics.hpp"
#include "exceptions/LibraryExceptions.hpp"
#include "utils.hpp"
#include <algorithm>
#include <functional>
#include <iomanip>
#include <map>
#include <sstream>

namespace
{
    // Хвърля се, когато входът свърши (Ctrl+D / Ctrl+Z или край на тестовия сценарий).
    // Не е LibraryException нарочно - да не го "хване" обработката на грешки в менюто.
    struct EndOfInput
    {
    };

    // Един ред от менюто: текст + какво да се изпълни.
    struct MenuItem
    {
        std::string label;
        std::function<void()> action;
    };
}

SoundShelfApp::SoundShelfApp(Storage &storage, MusicCatalog *catalog, std::istream &in, std::ostream &out)
    : storage(storage), catalog(catalog), in(in), out(out)
{
}

int SoundShelfApp::run()
{
    try
    {
        storage.load(library);
    }
    catch (const std::exception &e)
    {
        out << "Could not load saved data: " << e.what() << "\n";
        return 1;
    }

    out << "\n=== SoundShelf ===  (" << storage.describe() << ")\n";

    try
    {
        if (library.getAllUsers().empty())
            firstRunSetup();
        while (loginScreen())
            mainMenu();
    }
    catch (const EndOfInput &)
    {
        out << "\n";
    }

    save();
    out << "Bye!\n";
    return 0;
}

// ===================================================================== screens

void SoundShelfApp::firstRunSetup()
{
    out << "\nFirst start - there are no users yet. Let's create the administrator account.\n";
    std::string name = readText("Admin username: ");
    library.restoreUser(std::make_unique<Admin>(name));
    save();
    out << "Admin \"" << name << "\" created.\n";
}

bool SoundShelfApp::loginScreen()
{
    while (true)
    {
        out << "\n1. Log in\n0. Exit\n";
        if (readInt("> ", 0, 1) == 0)
            return false;

        std::string name = readText("Username: ");
        currentUser = library.findUser(name);
        if (currentUser)
        {
            out << "Welcome, " << currentUser->getUserName() << " (" << currentUser->getRoleLabel() << ")!\n";
            return true;
        }
        out << "No such user. Ask an admin to create your account.\n";
    }
}

void SoundShelfApp::mainMenu()
{
    // менюто се строи според ролята: обикновеният потребител не вижда админските опции
    std::vector<MenuItem> items{
        {"Browse all songs", [this] { browseSongs(); }},
        {"Search songs", [this] { searchSongs(); }},
        {"Play a song", [this] { playSong(); }},
        {"My playlists", [this] { showPlaylists(); }},
        {"Create playlist", [this] { createPlaylist(); }},
        {"Add song to playlist", [this] { addToPlaylist(); }},
        {"Remove song from playlist", [this] { removeFromPlaylist(); }},
        {"Delete playlist", [this] { deletePlaylist(); }},
        {"Rate & review a song", [this] { reviewSong(); }},
        {"Show reviews of a song", [this] { showReviews(); }},
        {"Statistics", [this] { showStatistics(); }},
    };
    if (currentUser->canManageLibrary())
    {
        items.push_back({"[admin] Add song", [this] { addSong(); }});
        items.push_back({"[admin] Remove song", [this] { removeSong(); }});
        if (catalog)
            items.push_back({"[admin] Import songs from " + catalog->name(), [this] { importFromCatalog(); }});
    }
    if (currentUser->canManageUsers())
        items.push_back({"[admin] Manage users", [this] { manageUsers(); }});

    while (true)
    {
        out << "\n--- Main menu (" << currentUser->getUserName() << ") ---\n";
        for (size_t i = 0; i < items.size(); i++)
            out << std::setw(2) << i + 1 << ". " << items[i].label << "\n";
        out << " 0. Log out\n";

        int choice = readInt("> ", 0, static_cast<int>(items.size()));
        if (choice == 0)
        {
            currentUser = nullptr;
            return;
        }

        // Всички грешки от домейна (липсваща песен, дубликат, без права...) се хващат ТУК,
        // на едно място: показваме съобщението и се връщаме в менюто, вместо програмата да умре.
        try
        {
            items[choice - 1].action();
            save(); // autosave след всяко действие - нищо не се губи при спиране на тока
        }
        catch (const LibraryException &e)
        {
            out << "Error: " << e.what() << "\n";
        }
        catch (const std::invalid_argument &)
        {
            out << "Error: invalid number\n";
        }
    }
}

// ===================================================================== songs

void SoundShelfApp::printSongs(const std::vector<AudioItem *> &songs)
{
    if (songs.empty())
    {
        out << "(no songs)\n";
        return;
    }
    for (size_t i = 0; i < songs.size(); i++)
    {
        const AudioItem *s = songs[i];
        out << std::setw(3) << i + 1 << ". " << s->getTitle() << " - " << s->getCreator()
            << "  [" << s->getTypeLabel() << ", " << genreName(s->getGenre()) << ", "
            << formatDuration(s->getDuration()) << "]\n";
    }
}

void SoundShelfApp::browseSongs()
{
    out << "\nAll songs:\n";
    printSongs(library.getAllItems());
}

void SoundShelfApp::searchSongs()
{
    std::string query = readText("Search for (title, artist, album or show): ");
    auto results = library.search(query);
    out << results.size() << " result(s):\n";
    printSongs(results);
}

AudioItem *SoundShelfApp::pickSong(const std::string &purpose)
{
    std::string query = readText("Find the song to " + purpose + " (empty = list all): ", true);
    auto results = query.empty() ? library.getAllItems() : library.search(query);
    if (results.empty())
        throw SongNotFoundException("No songs match \"" + query + "\"");
    printSongs(results);
    int index = readInt("Song number (0 = cancel): ", 0, static_cast<int>(results.size()));
    return index == 0 ? nullptr : results[index - 1];
}

void SoundShelfApp::playSong()
{
    if (AudioItem *song = pickSong("play"))
    {
        song->play(); // полиморфно: AlbumTrack и PodcastEpisode печатат различно
        out << "(played " << song->getPlayCount() << " time(s) this session)\n";
        library.refreshSmartPlaylists(); // "Most played" плейлистите може да са се променили
    }
}

void SoundShelfApp::requireAdmin(const std::string &what) const
{
    if (!currentUser->canManageLibrary())
        throw InvalidOperationException("Only admins can " + what);
}

void SoundShelfApp::addSong()
{
    requireAdmin("add songs");
    out << "Type: 1. Album track  2. Podcast episode\n";
    int type = readInt("> ", 1, 2);

    std::string title = readText("Title: ");
    std::string creator = readText(type == 1 ? "Artist: " : "Host: ");
    double duration = readPositive("Duration in seconds: ");
    Genre genre = readGenre();

    std::unique_ptr<AudioItem> song;
    if (type == 1)
    {
        std::string album = readText("Album: ");
        int track = readInt("Track number: ", 1, 999);
        int year = readInt("Release year: ", 1000, 3000);
        song = std::make_unique<AlbumTrack>(title, creator, duration, genre, album, track, year);
    }
    else
    {
        std::string show = readText("Show name: ");
        int episode = readInt("Episode number: ", 0, 100000);
        int day = readInt("Release day: ", 1, 31);
        int month = readInt("Release month: ", 1, 12);
        int year = readInt("Release year: ", 1000, 3000);
        song = std::make_unique<PodcastEpisode>(title, creator, duration, genre, show, episode, Date(day, month, year));
    }

    library.addSong(std::move(song), *currentUser);
    library.refreshSmartPlaylists();
    out << "Added \"" << title << "\".\n";
}

void SoundShelfApp::removeSong()
{
    requireAdmin("remove songs");
    AudioItem *song = pickSong("remove");
    if (!song)
        return;
    // копираме имената ПРЕДИ изтриването - след него song е висящ указател
    const std::string title = song->getTitle(), creator = song->getCreator();
    if (!readYesNo("Remove \"" + title + "\" from the library, all playlists and reviews?"))
        return;
    library.removeSong(title, creator, *currentUser);
    library.refreshSmartPlaylists();
    out << "Removed \"" << title << "\".\n";
}

void SoundShelfApp::importFromCatalog()
{
    requireAdmin("import songs");
    std::string term = readText("Search " + catalog->name() + " for: ");
    out << "Searching...\n";

    std::vector<std::unique_ptr<AudioItem>> found;
    try
    {
        found = catalog->search(term, 10);
    }
    catch (const std::exception &e)
    {
        throw LibraryException(std::string("Online search failed: ") + e.what());
    }
    if (found.empty())
    {
        out << "Nothing found.\n";
        return;
    }

    std::vector<AudioItem *> view;
    for (const auto &f : found)
        view.push_back(f.get());
    printSongs(view);

    std::string choice = readText("Numbers to import, separated by commas, or \"all\" (empty = cancel): ", true);
    if (choice.empty())
        return;

    std::vector<int> picks;
    if (toLower(choice) == "all")
        for (size_t i = 1; i <= found.size(); i++)
            picks.push_back(static_cast<int>(i));
    else
    {
        std::istringstream stream(choice);
        std::string part;
        while (std::getline(stream, part, ','))
        {
            int n = std::stoi(trim(part));
            if (n < 1 || n > static_cast<int>(found.size()))
                throw InvalidOperationException("No result number " + std::to_string(n));
            picks.push_back(n);
        }
    }

    int imported = 0;
    for (int n : picks)
    {
        auto &item = found[n - 1];
        if (!item)
            continue; // същият номер въведен два пъти - вече е преместен
        const std::string title = item->getTitle();
        try
        {
            library.addSong(std::move(item), *currentUser);
            imported++;
        }
        catch (const DuplicateSongException &)
        {
            out << "Skipped \"" << title << "\" - already in the library.\n";
        }
    }
    library.refreshSmartPlaylists();
    out << "Imported " << imported << " song(s).\n";
}

// ===================================================================== playlists

Playlist *SoundShelfApp::pickPlaylist(const std::string &purpose)
{
    const auto &playlists = currentUser->getPlaylists();
    if (playlists.empty())
        throw PlaylistNotFoundException("You have no playlists yet");
    for (size_t i = 0; i < playlists.size(); i++)
        out << std::setw(3) << i + 1 << ". " << playlists[i]->getInfo() << "\n";
    int index = readInt("Playlist to " + purpose + " (0 = cancel): ", 0, static_cast<int>(playlists.size()));
    return index == 0 ? nullptr : playlists[index - 1].get();
}

void SoundShelfApp::showPlaylists()
{
    if (Playlist *p = pickPlaylist("open"))
    {
        out << "\n" << p->getInfo() << " (" << formatDuration(p->getTotalDuration()) << ")\n";
        printSongs(p->getTracks());
    }
}

void SoundShelfApp::createPlaylist()
{
    std::string name = readText("Playlist name: ");
    for (const auto &p : currentUser->getPlaylists())
        if (toLower(p->getName()) == toLower(name))
            throw InvalidOperationException("You already have a playlist called \"" + name + "\"");

    out << "1. Manual (you pick the songs)\n2. Smart (filled automatically by a rule)\n";
    if (readInt("> ", 1, 2) == 1)
    {
        currentUser->addPlaylist(std::make_unique<ManualPlaylist>(name));
    }
    else
    {
        out << "Rule: 1. By genre  2. By artist  3. Most played\n";
        int rule = readInt("> ", 1, 3);
        std::unique_ptr<SmartPlaylist> smart;
        if (rule == 1)
            smart = std::make_unique<SmartPlaylist>(name, SmartCriteria::BY_GENRE, readGenre());
        else if (rule == 2)
            smart = std::make_unique<SmartPlaylist>(name, SmartCriteria::BY_ARTIST, Genre::OTHER, readText("Artist: "));
        else
            smart = std::make_unique<SmartPlaylist>(name, SmartCriteria::MOST_PLAYED, Genre::OTHER, "",
                                                    readInt("How many songs (top N): ", 1, 1000));
        smart->refresh(library.getAllItems());
        currentUser->addPlaylist(std::move(smart));
    }
    out << "Created \"" << name << "\".\n";
}

void SoundShelfApp::addToPlaylist()
{
    Playlist *p = pickPlaylist("add to");
    if (!p)
        return;
    if (AudioItem *song = pickSong("add"))
    {
        p->addTrack(song); // SmartPlaylist хвърля InvalidOperationException -> менюто го показва
        out << "Added to \"" << p->getName() << "\".\n";
    }
}

void SoundShelfApp::removeFromPlaylist()
{
    Playlist *p = pickPlaylist("remove from");
    if (!p)
        return;
    if (p->getTracks().empty())
        throw SongNotFoundException("Playlist \"" + p->getName() + "\" is empty");
    printSongs(p->getTracks());
    int index = readInt("Song number (0 = cancel): ", 0, static_cast<int>(p->getTrackCount()));
    if (index == 0)
        return;
    p->removeTrack(p->getTracks()[index - 1]);
    out << "Removed.\n";
}

void SoundShelfApp::deletePlaylist()
{
    Playlist *p = pickPlaylist("delete");
    if (!p)
        return;
    const std::string name = p->getName();
    if (readYesNo("Delete playlist \"" + name + "\"?"))
    {
        currentUser->removePlaylist(name);
        out << "Deleted.\n";
    }
}

// ===================================================================== reviews

void SoundShelfApp::reviewSong()
{
    AudioItem *song = pickSong("review");
    if (!song)
        return;
    int rating = readInt("Rating 1-10: ", 1, 10);
    std::string text = readText("Comment (optional): ", true);
    library.getReviews().addReview(song, Review(currentUser->getUserName(), rating, text));
    out << "Thanks! Average for \"" << song->getTitle() << "\" is now "
        << std::fixed << std::setprecision(1) << library.getReviews().getAverageRating(song) << "\n";
    out.unsetf(std::ios::fixed);
}

void SoundShelfApp::showReviews()
{
    AudioItem *song = pickSong("see reviews of");
    if (!song)
        return;
    const auto &reviews = library.getReviews().getReviews(song);
    if (reviews.empty())
    {
        out << "No reviews yet.\n";
        return;
    }
    out << "\nReviews for \"" << song->getTitle() << "\" (average "
        << std::fixed << std::setprecision(1) << library.getReviews().getAverageRating(song) << "):\n";
    out.unsetf(std::ios::fixed);
    for (const Review &r : reviews)
        out << "  " << r.getRating() << "/10  " << r.getUsername() << (r.getText().empty() ? "" : ": " + r.getText()) << "\n";
}

// ===================================================================== statistics & users

void SoundShelfApp::showStatistics()
{
    LibraryStatistics stats;
    const auto all = library.getAllItems();
    double totalDuration = 0;
    for (const auto *s : all)
        totalDuration += s->getDuration();

    out << "\n--- Statistics ---\n";
    out << "Songs: " << all.size() << " (" << formatDuration(totalDuration) << " total)\n";
    out << "Users: " << library.getAllUsers().size() << "\n";
    out << "Plays this session: " << stats.getTotalPlayCount(all) << "\n";
    if (AudioItem *top = stats.getMostPlayed(all); top && top->getPlayCount() > 0)
        out << "Most played: " << top->getTitle() << " (" << top->getPlayCount() << ")\n";

    out << "By genre:\n";
    for (Genre g : allGenres())
    {
        auto inGenre = stats.getByGenre(all, g);
        if (!inGenre.empty())
            out << "  " << std::left << std::setw(11) << genreName(g) << std::right << inGenre.size() << "\n";
    }

    // топ 3 по среден рейтинг
    std::vector<std::pair<double, AudioItem *>> rated;
    for (const auto &[song, reviews] : library.getReviews().getAll())
        if (!reviews.empty())
            rated.push_back({library.getReviews().getAverageRating(song), song});
    std::sort(rated.begin(), rated.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (!rated.empty())
    {
        out << "Top rated:\n";
        for (size_t i = 0; i < rated.size() && i < 3; i++)
            out << "  " << std::fixed << std::setprecision(1) << rated[i].first << "  " << rated[i].second->getTitle() << "\n";
        out.unsetf(std::ios::fixed);
    }
}

void SoundShelfApp::manageUsers()
{
    out << "1. List users  2. Add user  3. Remove user  0. Back\n";
    switch (readInt("> ", 0, 3))
    {
    case 1:
        for (const User *u : library.getAllUsers())
            out << "  " << u->getUserName() << " (" << u->getRoleLabel() << ", "
                << u->getPlaylists().size() << " playlists)\n";
        break;
    case 2:
    {
        std::string name = readText("New username: ");
        bool admin = readYesNo("Should this user be an admin?");
        if (admin)
            library.addUser(std::make_unique<Admin>(name), *currentUser);
        else
            library.addUser(std::make_unique<RegularUser>(name), *currentUser);
        out << "User \"" << name << "\" created.\n";
        break;
    }
    case 3:
    {
        std::string name = readText("Username to remove: ");
        if (readYesNo("Remove \"" + name + "\" and all their playlists?"))
        {
            library.removeUser(name, *currentUser);
            out << "Removed.\n";
        }
        break;
    }
    default:
        break;
    }
}

// ===================================================================== input helpers

std::string SoundShelfApp::readLine(const std::string &prompt)
{
    out << prompt << std::flush;
    std::string line;
    if (!std::getline(in, line))
        throw EndOfInput{};
    if (!line.empty() && line.back() == '\r') // Windows "\r\n"
        line.pop_back();
    return trim(line);
}

std::string SoundShelfApp::readText(const std::string &prompt, bool allowEmpty)
{
    while (true)
    {
        std::string text = readLine(prompt);
        // '|' е разделителят в текстовите файлове - не го пускаме в данните
        if (text.find('|') != std::string::npos)
            out << "Please don't use the '|' character.\n";
        else if (text.empty() && !allowEmpty)
            out << "This can't be empty.\n";
        else
            return text;
    }
}

int SoundShelfApp::readInt(const std::string &prompt, int min, int max)
{
    while (true)
    {
        std::string text = readLine(prompt);
        try
        {
            size_t used = 0;
            int value = std::stoi(text, &used);
            if (used == text.size() && value >= min && value <= max)
                return value;
        }
        catch (const std::exception &)
        {
            // не е число -> питаме пак
        }
        out << "Please enter a number from " << min << " to " << max << ".\n";
    }
}

double SoundShelfApp::readPositive(const std::string &prompt)
{
    while (true)
    {
        std::string text = readLine(prompt);
        try
        {
            size_t used = 0;
            double value = std::stod(text, &used);
            if (used == text.size() && value > 0)
                return value;
        }
        catch (const std::exception &)
        {
        }
        out << "Please enter a positive number.\n";
    }
}

bool SoundShelfApp::readYesNo(const std::string &prompt)
{
    while (true)
    {
        std::string answer = toLower(readLine(prompt + " (y/n): "));
        if (answer == "y" || answer == "yes")
            return true;
        if (answer == "n" || answer == "no")
            return false;
    }
}

Genre SoundShelfApp::readGenre()
{
    const auto &genres = allGenres();
    out << "Genre:";
    for (size_t i = 0; i < genres.size(); i++)
        out << "  " << i + 1 << ". " << genreName(genres[i]);
    out << "\n";
    return genres[readInt("> ", 1, static_cast<int>(genres.size())) - 1];
}

void SoundShelfApp::save()
{
    try
    {
        storage.save(library);
    }
    catch (const std::exception &e)
    {
        out << "WARNING: could not save: " << e.what() << "\n";
    }
}
