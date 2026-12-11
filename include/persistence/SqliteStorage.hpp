#ifndef SQLITE_STORAGE_HPP
#define SQLITE_STORAGE_HPP

#include "persistence/Storage.hpp"
#include <string>

struct sqlite3;

// Version 3: всичко се пази в една SQLite база данни (един файл, напр. data/soundshelf.db).
// Разлика с текстовите файлове: истински двигател със SQL заявки, типове на колоните,
// ограничения (CHECK, FOREIGN KEY) и транзакции - записът става "всичко или нищо".
class SqliteStorage : public Storage
{
public:
    explicit SqliteStorage(std::string dbPath);
    ~SqliteStorage() override;

    // RAII клас, който притежава ресурс (връзката към базата) -> забраняваме копиране,
    // иначе две копия биха затворили една и съща връзка два пъти
    SqliteStorage(const SqliteStorage &) = delete;
    SqliteStorage &operator=(const SqliteStorage &) = delete;

    void save(const Library &library) override;
    void load(Library &library) override;
    std::string describe() const override;

private:
    void createSchema();
    void exec(const std::string &sql);

    std::string dbPath;
    sqlite3 *db = nullptr;
};

#endif
