#include "utils.hpp"
#include <algorithm>
#include <cctype>

std::string toLower(const std::string& str)
{
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c)
                   { return std::tolower(c); });
    return result;
}

std::string trim(const std::string &str)
{
    const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    auto begin = std::find_if(str.begin(), str.end(), notSpace);
    auto end = std::find_if(str.rbegin(), str.rend(), notSpace).base();
    return begin < end ? std::string(begin, end) : std::string{};
}

std::string genreName(Genre genre)
{
    switch (genre)
    {
    case Genre::ROCK: return "Rock";
    case Genre::POP: return "Pop";
    case Genre::JAZZ: return "Jazz";
    case Genre::CLASSICAL: return "Classical";
    case Genre::HIPHOP: return "Hip-Hop";
    case Genre::ELECTRONIC: return "Electronic";
    case Genre::METAL: return "Metal";
    case Genre::OTHER: return "Other";
    }
    return "Other";
}

const std::vector<Genre> &allGenres()
{
    static const std::vector<Genre> genres{Genre::ROCK, Genre::POP, Genre::JAZZ, Genre::CLASSICAL,
                                           Genre::HIPHOP, Genre::ELECTRONIC, Genre::METAL, Genre::OTHER};
    return genres;
}

std::string formatDuration(double seconds)
{
    const int total = static_cast<int>(seconds + 0.5);
    const int secs = total % 60;
    return std::to_string(total / 60) + ":" + (secs < 10 ? "0" : "") + std::to_string(secs);
}
