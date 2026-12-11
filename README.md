# SoundShelf

A console music library written in modern C++17. It manages songs and podcast
episodes, users with roles, manual and rule-based "smart" playlists, ratings and
reviews. Data is stored in **SQLite** (or plain text files), and admins can
**import real songs from the iTunes Search API**.

I built it in four versions to practise object-oriented design, persistence and
working with a web API:

| Version | What it adds |
|---|---|
| v1 | Class hierarchies: `AudioItem`, `User`, `Playlist`, exceptions |
| v2 | Interactive console menu, saving everything to text files |
| v3 | SQLite database storage behind a common `Storage` interface |
| v4 | Online song search and import (iTunes Search API, JSON) |

## Features

- Log in as an **Admin** (manages songs and users) or a **Regular user**
- Browse, search and play songs and podcast episodes
- **Manual playlists** and **smart playlists** that fill themselves by genre, artist or most played
- Rate and review songs, with averages and a top-rated list
- Statistics by genre, play counts and total duration
- Autosave after every action; text-file data is migrated to SQLite automatically
- Online import from iTunes with duplicate detection

## Architecture

```mermaid
classDiagram
    direction LR
    class AudioItem { <<abstract>> }
    AudioItem <|-- AlbumTrack
    AudioItem <|-- PodcastEpisode
    class User { <<abstract>> }
    User <|-- Admin
    User <|-- RegularUser
    class Playlist { <<abstract>> }
    Playlist <|-- ManualPlaylist
    Playlist <|-- SmartPlaylist
    class Storage { <<interface>> }
    Storage <|-- TextFileStorage
    Storage <|-- SqliteStorage
    class MusicCatalog { <<interface>> }
    MusicCatalog <|-- ITunesCatalog
    class HttpClient { <<interface>> }
    HttpClient <|-- WinHttpClient
    HttpClient <|-- CurlHttpClient

    Library *-- AudioItem : owns
    Library *-- User : owns
    Library *-- ReviewManager
    User *-- Playlist : owns
    Playlist o-- AudioItem : refers to
    SoundShelfApp --> Library
    SoundShelfApp --> Storage
    SoundShelfApp --> MusicCatalog
    ITunesCatalog --> HttpClient
```

Key design decisions:

- **Ownership with smart pointers.** `Library` owns songs and users through
  `std::unique_ptr`; playlists and reviews only *refer* to songs with raw pointers.
  Removing a song therefore also purges it from every playlist and its reviews,
  so no dangling pointers remain.
- **Interfaces at the edges.** The menu only knows `Storage` and `MusicCatalog`.
  Switching between text files and SQLite, or adding another music API, needs no
  change to the menu code.
- **Persistence by ID.** Memory addresses can't be saved, so each song's position
  is its ID. Playlists and reviews store IDs, which are turned back into pointers
  on load (songs → users → playlists → reviews).
- **Safe SQL.** All queries are prepared statements with bound parameters (no SQL
  injection), wrapped in RAII classes. Each save runs in one transaction, so it
  either fully succeeds or leaves the old data untouched.
- **Testable I/O.** `SoundShelfApp` reads from an `std::istream`, so whole user
  sessions are tested with scripted input. The iTunes parser is tested offline
  with recorded JSON and a fake HTTP client.

## Building

Requirements: a C++17 compiler and CMake 3.15+. SQLite and the JSON library are
included in `third_party/`, so there is nothing else to install.

```bash
cmake -S . -B build
cmake --build build
```

**Windows (MinGW / VS Code):** the same commands work. Online search uses WinHTTP,
which is part of Windows.

**Linux / macOS:** online search needs libcurl (`sudo apt install libcurl4-openssl-dev`).
Without it the app still builds and runs, with the import menu hidden.

## Running

```bash
build/soundshelf                    # SQLite database in data/soundshelf.db
build/soundshelf --storage text     # text files in data/ (v2 format)
build/soundshelf --data mydata      # use another data folder
build/soundshelf --offline          # disable online search
```

On first start you create the admin account. Log in as the admin to add songs or
import them from iTunes, then create regular users from **Manage users**.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

12 test programs cover the class hierarchies, both storage back-ends (with a
shared round-trip test), an SQL injection attempt, removing songs that are in
playlists, the iTunes JSON parser and full scripted menu sessions.

## Project layout

```
include/            headers (api/, app/, persistence/, exceptions/)
src/                implementation
tests/              one executable per test file, run with ctest
third_party/        SQLite amalgamation and nlohmann/json
```

## Known limitations

- Users log in with a username only; there are no passwords.
- Play counts reset when the program restarts.
- The menu and data are in English and assume UTF-8 text.
