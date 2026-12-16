cmake_minimum_required(VERSION 3.16)
project(phone_book LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(phone-book-core STATIC
    src/Contact.cpp
    src/ContactService.cpp
    src/ContactValidator.cpp
    src/FileContactRepository.cpp
    src/Text.cpp
)
target_include_directories(phone-book-core PUBLIC src)
target_compile_features(phone-book-core PUBLIC cxx_std_20)

add_executable(phone-book src/main.cpp src/ConsoleApp.cpp)
target_link_libraries(phone-book PRIVATE phone-book-core)

if(MSVC)
    set(phone_book_warnings /W4 /utf-8)
else()
    set(phone_book_warnings -Wall -Wextra -Wpedantic)
endif()
target_compile_options(phone-book-core PRIVATE ${phone_book_warnings})
target_compile_options(phone-book PRIVATE ${phone_book_warnings})

option(PHONE_BOOK_BUILD_GUI "Build the Qt Widgets app with PostgreSQL support" OFF)
if(PHONE_BOOK_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    list(APPEND PostgreSQL_ADDITIONAL_VERSIONS 19 18)
    find_package(PostgreSQL REQUIRED)
    add_executable(phone-book-gui
        src/gui/main.cpp
        src/gui/ContactDialog.cpp
        src/gui/MainWindow.cpp
        src/PostgresContactRepository.cpp
    )
    target_link_libraries(phone-book-gui PRIVATE
        phone-book-core Qt6::Widgets PostgreSQL::PostgreSQL
    )
    target_compile_options(phone-book-gui PRIVATE ${phone_book_warnings})
endif()
