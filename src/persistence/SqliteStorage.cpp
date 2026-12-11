#include "persistence/SqliteStorage.hpp"
#include "persistence/PersistenceHelpers.hpp"
#include "Library.hpp"
#include "AlbumTrack.hpp"
#include "PodcastEpisode.hpp"
#include "ManualPlaylist.hpp"
#include "SmartPlaylist.hpp"
#include "exceptions/LibraryExceptions.hpp"
#include "sqlite3.h"
#include <filesystem>
#include <map>

namespace
{
    // RAII обвивка около sqlite3_stmt ("подготвена заявка").
    // Деструкторът винаги вика sqlite3_finalize -> няма изтичане на памет, дори при exception.
    class Statement
    {
    public:
        Statement(sqlite3 *db, const std::string &sql) : db(db)
        {
            if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
                throw LibraryException(std::string("SQL error: ") + sqlite3_errmsg(db) + " in: " + sql);
        }
        ~Statement() { sqlite3_finalize(stmt); }
        Statement(const Statement &) = delete;
        Statement &operator=(const Statement &) = delete;

        // ?-параметрите се номерират от 1.
        // ВАЖНО (сигурност): стойностите НИКОГА не се "лепят" в SQL текста.
        // Ако заглавие е  x'); DROP TABLE songs; --  то се записва просто като текст,
        // защото базата получава заявката и данните ОТДЕЛНО. Така се предпазваме от SQL injection.
        Statement &bind(int index, const std::string &value)
        {
            check(sqlite3_bind_text(stmt, index, value.c_str(), -1, SQLITE_TRANSIENT));
            return *this;
        }
        Statement &bind(int index, int value)
        {
            check(sqlite3_bind_int(stmt, index, value));
            return *this;
        }
        Statement &bind(int index, double value)
        {
            check(sqlite3_bind_double(stmt, index, value));
            return *this;
        }
        Statement &bindNull(int index)
        {
            check(sqlite3_bind_null(stmt, index));
            return *this;
        }

        // за INSERT/UPDATE/DELETE: изпълнява и подготвя заявката за следващо ползване
        void run()
        {
            if (sqlite3_step(stmt) != SQLITE_DONE)
                throw LibraryException(std::string("SQL error: ") + sqlite3_errmsg(db));
            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
        }

        // за SELECT: true докато има още редове
        bool next()
        {
            int rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW)
                return true;
            if (rc == SQLITE_DONE)
                return false;
            throw LibraryException(std::string("SQL error: ") + sqlite3_errmsg(db));
        }

        // връща SELECT заявката в началото, за да я изпълним пак с нови параметри
        void reset()
        {
            sqlite3_reset(stmt);
            sqlite3_clear_bindings(stmt);
        }

        // колоните се номерират от 0
        int getInt(int col) const { return sqlite3_column_int(stmt, col); }
        double getDouble(int col) const { return sqlite3_column_double(stmt, col); }
        std::string getText(int col) const
        {
            const unsigned char *text = sqlite3_column_text(stmt, col);
            return text ? reinterpret_cast<const char *>(text) : "";
        }

    private:
        void check(int rc)
        {
            if (rc != SQLITE_OK)
                throw LibraryException(std::string("SQL bind error: ") + sqlite3_errmsg(db));
        }

        sqlite3 *db;
        sqlite3_stmt *stmt = nullptr;
    };

    // Транзакция с RAII: ако не стигнем до commit() (напр. заради exception),
    // деструкторът прави ROLLBACK -> базата остава в старото си, цяло състояние.
    class Transaction
    {
    public:
        explicit Transaction(sqlite3 *db) : db(db) { exec("BEGIN"); }
        ~Transaction()
        {
            if (!committed)
                sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
        }
        void commit()
        {
            exec("COMMIT");
            committed = true;
        }

    private:
        void exec(const char *sql)
        {
            char *err = nullptr;
            if (sqlite3_exec(db, sql, nullptr, nullptr, &err) != SQLITE_OK)
            {
                std::string msg = err ? err : "unknown";
                sqlite3_free(err);
                throw LibraryException("SQL error: " + msg);
            }
        }
        sqlite3 *db;
        bool committed = false;
    };
}

SqliteStorage::SqliteStorage(std::string path)
    : dbPath(std::move(path))
{
    const auto parent = std::filesystem::path(dbPath).parent_path();
    if (!parent.empty())
        std::filesystem::create_directories(parent);

    if (sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK)
    {
        std::string msg = db ? sqlite3_errmsg(db) : "out of memory";
        sqlite3_close(db);
        db = nullptr;
        throw LibraryException("Cannot open database " + dbPath + ": " + msg);
    }
    exec("PRAGMA foreign_keys = ON"); // в SQLite проверката на FOREIGN KEY е изключена по подразбиране
    createSchema();
}

SqliteStorage::~SqliteStorage()
{
    sqlite3_close(db);
}

std::string SqliteStorage::describe() const
{
    return "SQLite database " + dbPath;
}

void SqliteStorage::exec(const std::string &sql)
{
    char *err = nullptr;
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK)
    {
        std::string msg = err ? err : "unknown";
        sqlite3_free(err);
        throw LibraryException("SQL error: " + msg);
    }
}

void SqliteStorage::createSchema()
{
    // id на песента = позицията ѝ в библиотеката (както в текстовия вариант)
    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS songs (
            id             INTEGER PRIMARY KEY,
            type           TEXT    NOT NULL CHECK (type IN ('ALBUM', 'PODCAST')),
            title          TEXT    NOT NULL,
            creator        TEXT    NOT NULL,
            duration       REAL    NOT NULL CHECK (duration > 0),
            genre          INTEGER NOT NULL,
            album          TEXT,
            track_number   INTEGER,
            show_name      TEXT,
            episode_number INTEGER,
            release_day    INTEGER,
            release_month  INTEGER,
            release_year   INTEGER
        );

        CREATE TABLE IF NOT EXISTS users (
            id       INTEGER PRIMARY KEY,
            username TEXT NOT NULL UNIQUE COLLATE NOCASE,
            role     TEXT NOT NULL CHECK (role IN ('ADMIN', 'REGULAR'))
        );

        CREATE TABLE IF NOT EXISTS playlists (
            id          INTEGER PRIMARY KEY,
            owner_id    INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
            name        TEXT    NOT NULL,
            type        TEXT    NOT NULL CHECK (type IN ('MANUAL', 'SMART')),
            criteria    INTEGER,
            genre       INTEGER,
            artist      TEXT,
            track_limit INTEGER
        );

        CREATE TABLE IF NOT EXISTS playlist_tracks (
            playlist_id INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
            position    INTEGER NOT NULL,
            song_id     INTEGER NOT NULL REFERENCES songs(id) ON DELETE CASCADE,
            PRIMARY KEY (playlist_id, position)
        );

        CREATE TABLE IF NOT EXISTS reviews (
            id       INTEGER PRIMARY KEY,
            song_id  INTEGER NOT NULL REFERENCES songs(id) ON DELETE CASCADE,
            username TEXT    NOT NULL,
            rating   INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 10),
            text     TEXT    NOT NULL
        );
    )SQL");
}

// ===================================================================== SAVE
// Пълна "снимка": в една транзакция трием старото и вкарваме текущото състояние.
// За малка лична библиотека това е просто и надеждно.

void SqliteStorage::save(const Library &library)
{
    Transaction tx(db);

    // редът на триене е обратен на зависимостите (децата преди родителите)
    exec("DELETE FROM playlist_tracks; DELETE FROM reviews; DELETE FROM playlists; DELETE FROM users; DELETE FROM songs;");

    // --- песни
    Statement insertSong(db,
        "INSERT INTO songs (id, type, title, creator, duration, genre, album, track_number,"
        " show_name, episode_number, release_day, release_month, release_year)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");

    const auto songs = library.getAllItems();
    for (size_t i = 0; i < songs.size(); i++)
    {
        const AudioItem *s = songs[i];
        insertSong.bind(1, static_cast<int>(i))
            .bind(3, s->getTitle())
            .bind(4, s->getCreator())
            .bind(5, s->getDuration())
            .bind(6, static_cast<int>(s->getGenre()));

        if (const auto *album = dynamic_cast<const AlbumTrack *>(s))
        {
            insertSong.bind(2, std::string("ALBUM"))
                .bind(7, album->getAlbumName())
                .bind(8, album->getTrackNumber())
                .bindNull(9).bindNull(10).bindNull(11).bindNull(12)
                .bind(13, album->getReleaseYear());
        }
        else if (const auto *pod = dynamic_cast<const PodcastEpisode *>(s))
        {
            const Date d = pod->getReleaseDate();
            insertSong.bind(2, std::string("PODCAST"))
                .bindNull(7).bindNull(8)
                .bind(9, pod->getShowName())
                .bind(10, pod->getEpisodeNumber())
                .bind(11, d.getDay())
                .bind(12, d.getMonth())
                .bind(13, d.getYear());
        }
        else
            throw LibraryException("Don't know how to store " + s->getTypeLabel());
        insertSong.run();
    }

    // --- потребители, плейлисти, тракове
    Statement insertUser(db, "INSERT INTO users (id, username, role) VALUES (?, ?, ?)");
    Statement insertPlaylist(db,
        "INSERT INTO playlists (id, owner_id, name, type, criteria, genre, artist, track_limit)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    Statement insertTrack(db, "INSERT INTO playlist_tracks (playlist_id, position, song_id) VALUES (?, ?, ?)");

    int userId = 0, playlistId = 0;
    for (const User *u : library.getAllUsers())
    {
        insertUser.bind(1, userId).bind(2, u->getUserName()).bind(3, persistence::roleTag(*u)).run();

        for (const auto &p : u->getPlaylists())
        {
            insertPlaylist.bind(1, playlistId).bind(2, userId).bind(3, p->getName())
                .bind(4, persistence::playlistTag(*p));

            if (const SmartPlaylist *smart = persistence::asSmart(*p))
            {
                insertPlaylist.bind(5, static_cast<int>(smart->getCriteria()))
                    .bind(6, static_cast<int>(smart->getGenreFilter()))
                    .bind(7, smart->getArtistFilter())
                    .bind(8, smart->getLimit())
                    .run();
            }
            else
            {
                insertPlaylist.bindNull(5).bindNull(6).bindNull(7).bindNull(8).run();
                const auto &tracks = p->getTracks();
                for (size_t pos = 0; pos < tracks.size(); pos++)
                    insertTrack.bind(1, playlistId).bind(2, static_cast<int>(pos))
                        .bind(3, library.indexOf(tracks[pos])).run();
            }
            playlistId++;
        }
        userId++;
    }

    // --- ревюта
    Statement insertReview(db, "INSERT INTO reviews (song_id, username, rating, text) VALUES (?, ?, ?, ?)");
    // map-ът е подреден по адрес в паметта -> записваме по ред на песните, за да е детерминистично
    for (const AudioItem *song : songs)
        for (const Review &r : library.getReviews().getReviews(const_cast<AudioItem *>(song)))
            insertReview.bind(1, library.indexOf(song)).bind(2, r.getUsername())
                .bind(3, r.getRating()).bind(4, r.getText()).run();

    tx.commit();
}

// ===================================================================== LOAD

void SqliteStorage::load(Library &library)
{
    library.clear();

    // --- песни
    std::map<int, AudioItem *> songById;
    Statement songs(db,
        "SELECT id, type, title, creator, duration, genre, album, track_number,"
        " show_name, episode_number, release_day, release_month, release_year"
        " FROM songs ORDER BY id");
    while (songs.next())
    {
        const std::string type = songs.getText(1);
        const std::string title = songs.getText(2), creator = songs.getText(3);
        const double duration = songs.getDouble(4);
        const auto genre = static_cast<Genre>(songs.getInt(5));

        std::unique_ptr<AudioItem> item;
        if (type == "ALBUM")
            item = std::make_unique<AlbumTrack>(title, creator, duration, genre,
                                                songs.getText(6), songs.getInt(7), songs.getInt(12));
        else
            item = std::make_unique<PodcastEpisode>(title, creator, duration, genre, songs.getText(8), songs.getInt(9),
                                                    Date(songs.getInt(10), songs.getInt(11), songs.getInt(12)));
        AudioItem *raw = item.get();
        library.restoreSong(std::move(item));
        songById[songs.getInt(0)] = raw;
    }

    // --- потребители
    std::map<int, User *> userById;
    Statement users(db, "SELECT id, username, role FROM users ORDER BY id");
    while (users.next())
    {
        auto user = persistence::makeUser(users.getText(2), users.getText(1));
        userById[users.getInt(0)] = user.get();
        library.restoreUser(std::move(user));
    }

    // --- плейлисти; траковете идват с JOIN-подобна втора заявка по playlist_id
    Statement playlists(db,
        "SELECT id, owner_id, name, type, criteria, genre, artist, track_limit FROM playlists ORDER BY id");
    Statement tracks(db, "SELECT song_id FROM playlist_tracks WHERE playlist_id = ? ORDER BY position");
    while (playlists.next())
    {
        User *owner = userById.at(playlists.getInt(1));
        const std::string name = playlists.getText(2);

        if (playlists.getText(3) == "SMART")
        {
            owner->addPlaylist(std::make_unique<SmartPlaylist>(
                name, static_cast<SmartCriteria>(playlists.getInt(4)), static_cast<Genre>(playlists.getInt(5)),
                playlists.getText(6), playlists.getInt(7)));
        }
        else
        {
            auto manual = std::make_unique<ManualPlaylist>(name);
            tracks.bind(1, playlists.getInt(0));
            while (tracks.next())
                manual->addTrack(songById.at(tracks.getInt(0)));
            tracks.reset(); // за да може заявката да се ползва пак за следващия плейлист
            owner->addPlaylist(std::move(manual));
        }
    }

    // --- ревюта
    Statement reviews(db, "SELECT song_id, username, rating, text FROM reviews ORDER BY id");
    while (reviews.next())
        library.getReviews().addReview(songById.at(reviews.getInt(0)),
                                       Review(reviews.getText(1), reviews.getInt(2), reviews.getText(3)));

    library.refreshSmartPlaylists();
}
