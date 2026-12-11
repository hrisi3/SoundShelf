#ifndef STORAGE_HPP
#define STORAGE_HPP

#include <string>

class Library;

// Абстрактен "договор" за записване/зареждане на цялото състояние на библиотеката.
// Приложението знае САМО за този интерфейс - не му пука дали отдолу има текстови
// файлове (TextFileStorage) или база данни (SqliteStorage). Така можем да сменим
// начина на съхранение, без да пипаме нито ред от менюто. (Dependency inversion)
class Storage
{
public:
    virtual ~Storage() = default;

    // записва песни, потребители, плейлисти и ревюта
    virtual void save(const Library &library) = 0;

    // изчиства библиотеката и я пълни наново от съхраненото състояние
    virtual void load(Library &library) = 0;

    // кратко описание за менюто, напр. "text files in data/"
    virtual std::string describe() const = 0;
};

#endif
