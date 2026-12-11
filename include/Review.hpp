#ifndef REVIEW_HPP
#define REVIEW_HPP

#include <string>

class Review
{
public:
    Review(std::string username, int rating, std::string text);

    const std::string &getUsername() const { return username; }
    int getRating() const { return rating; }
    const std::string &getText() const { return text; }

private:
    // редът на деклариране = редът на инициализация (C++ винаги ползва реда от класа,
    // не реда в списъка на конструктора), затова username е първи
    std::string username;
    int rating; // 1-10
    std::string text;
};

#endif