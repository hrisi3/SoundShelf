#include "persistence/TextFileStorage.hpp"
#include "persistence/LibraryFileIO.hpp"
#include "persistence/PersistenceHelpers.hpp"
#include "Library.hpp"
#include "ManualPlaylist.hpp"
#include "SmartPlaylist.hpp"
#include "exceptions/LibraryExceptions.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
    // отваря файл за писане или хвърля - за да не "мълчим", ако дискът е пълен/няма права
    std::ofstream openForWrite(const std::string &path)
    {
        std::ofstream out(path);
        if (!out)
            throw LibraryException("Cannot open " + path + " for writing");
        return out;
    }

    // чете първия ред (броя записи) и връща колко реда следват; 0 ако файлът липсва
    int readCount(std::ifstream &in)
    {
        int count = 0;
        if (in >> count)
            in.ignore(); // изяжда '\n' след числото (същия трик като в loadSongs)
        return count;
    }

    std::string nextField(std::istringstream &stream)
    {
        std::string field;
        std::getline(stream, field, '|');
        return field;
    }

    std::vector<std::string> readLines(const std::string &path)
    {
        std::vector<std::string> lines;
        std::ifstream in(path);
        if (!in)
            return lines; // няма файл -> няма записи
        int count = readCount(in);
        for (int i = 0; i < count; i++)
        {
            std::string line;
            if (!std::getline(in, line))
                throw LibraryException("Corrupted file " + path);
            lines.push_back(line);
        }
        return lines;
    }
}

TextFileStorage::TextFileStorage(std::string directory)
    : directory(std::move(directory))
{
}

std::string TextFileStorage::pathOf(const std::string &fileName) const
{
    return (std::filesystem::path(directory) / fileName).string();
}

std::string TextFileStorage::describe() const
{
    return "text files in " + directory + "/";
}

// ---------------------------------------------------------------- SAVE

void TextFileStorage::save(const Library &library)
{
    std::filesystem::create_directories(directory);
    LibraryFileIO::saveSongs(pathOf("songs.txt"), library.getAllItems());
    saveUsers(library);
    savePlaylists(library);
    saveReviews(library);
}

void TextFileStorage::saveUsers(const Library &library) const
{
    auto out = openForWrite(pathOf("users.txt"));
    const auto users = library.getAllUsers();
    out << users.size() << "\n";
    for (const User *u : users)
        out << persistence::roleTag(*u) << "|" << u->getUserName() << "\n";
}

void TextFileStorage::savePlaylists(const Library &library) const
{
    // първо събираме редовете, за да знаем броя за първия ред на файла
    std::vector<std::string> lines;
    for (const User *u : library.getAllUsers())
    {
        for (const auto &p : u->getPlaylists())
        {
            std::ostringstream line;
            line << persistence::playlistTag(*p) << "|" << u->getUserName() << "|" << p->getName() << "|";

            if (const SmartPlaylist *smart = persistence::asSmart(*p))
            {
                // smart плейлистът НЕ пази песните си - пази правилото и се преизчислява при зареждане
                line << static_cast<int>(smart->getCriteria()) << "|"
                     << static_cast<int>(smart->getGenreFilter()) << "|"
                     << smart->getArtistFilter() << "|"
                     << smart->getLimit();
            }
            else
            {
                // manual: брой + ID-тата на песните, разделени със запетая
                line << p->getTrackCount() << "|";
                for (size_t i = 0; i < p->getTracks().size(); i++)
                {
                    if (i > 0)
                        line << ",";
                    line << library.indexOf(p->getTracks()[i]);
                }
            }
            lines.push_back(line.str());
        }
    }

    auto out = openForWrite(pathOf("playlists.txt"));
    out << lines.size() << "\n";
    for (const auto &l : lines)
        out << l << "\n";
}

void TextFileStorage::saveReviews(const Library &library) const
{
    std::vector<std::string> lines;
    for (const auto &[song, reviews] : library.getReviews().getAll()) // structured binding (C++17)
    {
        const int songId = library.indexOf(song);
        for (const Review &r : reviews)
            lines.push_back(std::to_string(songId) + "|" + r.getUsername() + "|" +
                            std::to_string(r.getRating()) + "|" + r.getText());
    }

    auto out = openForWrite(pathOf("reviews.txt"));
    out << lines.size() << "\n";
    for (const auto &l : lines)
        out << l << "\n";
}

// ---------------------------------------------------------------- LOAD
// Редът е задължителен: песни -> потребители -> плейлисти -> ревюта
// (всяко следващо нещо сочи към предишните)

void TextFileStorage::load(Library &library)
{
    library.clear();
    for (auto &song : LibraryFileIO::loadSongs(pathOf("songs.txt")))
        library.restoreSong(std::move(song));
    loadUsers(library);
    loadPlaylists(library);
    loadReviews(library);
    library.refreshSmartPlaylists();
}

void TextFileStorage::loadUsers(Library &library) const
{
    for (const auto &line : readLines(pathOf("users.txt")))
    {
        std::istringstream stream(line);
        std::string role = nextField(stream);
        std::string name = nextField(stream);
        library.restoreUser(persistence::makeUser(role, name));
    }
}

void TextFileStorage::loadPlaylists(Library &library) const
{
    const auto songs = library.getAllItems(); // songs[id] -> истинския указател

    for (const auto &line : readLines(pathOf("playlists.txt")))
    {
        std::istringstream stream(line);
        const std::string type = nextField(stream);
        const std::string owner = nextField(stream);
        const std::string name = nextField(stream);

        User *user = library.findUser(owner);
        if (!user)
            throw LibraryException("Playlist \"" + name + "\" belongs to unknown user " + owner);

        if (type == "SMART")
        {
            auto criteria = static_cast<SmartCriteria>(std::stoi(nextField(stream)));
            auto genre = static_cast<Genre>(std::stoi(nextField(stream)));
            std::string artist = nextField(stream);
            int limit = std::stoi(nextField(stream));
            user->addPlaylist(std::make_unique<SmartPlaylist>(name, criteria, genre, artist, limit));
        }
        else if (type == "MANUAL")
        {
            auto playlist = std::make_unique<ManualPlaylist>(name);
            nextField(stream); // броят - за четимост на файла, тук не ни трябва
            std::string ids = nextField(stream);

            // "0,1,3" -> 0, 1, 3 -> songs[0], songs[1], songs[3]
            std::istringstream idStream(ids);
            std::string idText;
            while (std::getline(idStream, idText, ','))
            {
                const int id = std::stoi(idText);
                if (id < 0 || id >= static_cast<int>(songs.size()))
                    throw LibraryException("Playlist \"" + name + "\" refers to missing song #" + idText);
                playlist->addTrack(songs[id]); // "преводът" от число към адрес в паметта
            }
            user->addPlaylist(std::move(playlist));
        }
        else
            throw LibraryException("Unknown playlist type: " + type);
    }
}

void TextFileStorage::loadReviews(Library &library) const
{
    const auto songs = library.getAllItems();
    for (const auto &line : readLines(pathOf("reviews.txt")))
    {
        std::istringstream stream(line);
        const int songId = std::stoi(nextField(stream));
        const std::string username = nextField(stream);
        const int rating = std::stoi(nextField(stream));
        std::string text;
        std::getline(stream, text); // текстът е последен -> четем остатъка от реда наведнъж

        if (songId < 0 || songId >= static_cast<int>(songs.size()))
            throw LibraryException("Review refers to missing song #" + std::to_string(songId));
        library.getReviews().addReview(songs[songId], Review(username, rating, text));
    }
}
