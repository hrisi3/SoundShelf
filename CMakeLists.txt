cmake_minimum_required(VERSION 3.15)
project(Soundshelf VERSION 4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------------------------ външни библиотеки
# SQLite: официалният "amalgamation" - цялата база данни в един .c файл.
# Компилира се като отделна статична библиотека (на C, не на C++).
add_library(sqlite3 STATIC third_party/sqlite3/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sqlite3)
# THREADSAFE=0 и OMIT_LOAD_EXTENSION -> не ни трябват pthread/dl, по-лесно за Windows
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=0 SQLITE_OMIT_LOAD_EXTENSION)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(sqlite3 PRIVATE -w) # чужд код - не ни интересуват предупрежденията му
endif()

# ------------------------------------------------------------------ нашият код
# всички .cpp-та в src/, БЕЗ main.cpp -> една библиотека "soundshelf_core",
# която ползват и приложението, и тестовете (компилира се веднъж, не за всеки тест поотделно)
# като добавям нови .сpp ги хваща автоматично при следващия cmake --build build
file(GLOB_RECURSE ALL_SOURCES CONFIGURE_DEPENDS "src/*.cpp")
list(REMOVE_ITEM ALL_SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")

add_library(soundshelf_core STATIC ${ALL_SOURCES})
target_include_directories(soundshelf_core PUBLIC include third_party)
target_link_libraries(soundshelf_core PUBLIC sqlite3)

if(MSVC)
    target_compile_options(soundshelf_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(soundshelf_core PRIVATE -Wall -Wextra)
endif()

# ------------------------------------------------------------------ HTTP за Version 4
# Windows: WinHTTP е част от системата -> нищо за инсталиране.
# Linux/macOS: ползваме libcurl, ако е инсталирана; иначе приложението работи без онлайн търсене.
if(WIN32)
    target_compile_definitions(soundshelf_core PUBLIC SOUNDSHELF_HAS_WINHTTP)
    target_link_libraries(soundshelf_core PUBLIC winhttp)
else()
    find_package(CURL QUIET)
    if(CURL_FOUND)
        target_compile_definitions(soundshelf_core PUBLIC SOUNDSHELF_HAS_CURL)
        target_link_libraries(soundshelf_core PUBLIC CURL::libcurl)
    else()
        message(STATUS "libcurl not found - online song search will be disabled")
    endif()
endif()

# основното приложение
add_executable(soundshelf src/main.cpp)
target_link_libraries(soundshelf PRIVATE soundshelf_core)

# ------------------------------------------------------------------ тестове
# всеки .cpp в tests/ става СВОЯ executable цел (защото всеки има свой main())
# enable_testing + add_test -> всички тестове се пускат наведнъж с:  ctest --test-dir build
enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "tests/*.cpp")
foreach(test_src ${TEST_SOURCES})
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_include_directories(${test_name} PRIVATE tests)
    target_link_libraries(${test_name} PRIVATE soundshelf_core)
    add_test(NAME ${test_name} COMMAND ${test_name} WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
endforeach()
