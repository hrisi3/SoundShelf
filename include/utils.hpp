#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>
#include <vector>
#include "AudioItem.hpp"

std::string toLower(const std::string &str);

// маха интервалите в началото и края
std::string trim(const std::string &str);

// жанр <-> текст (за менюто и за импорт от API)
std::string genreName(Genre genre);
const std::vector<Genre> &allGenres();

// "1:05" за 65 секунди
std::string formatDuration(double seconds);

#endif
