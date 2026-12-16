cmake_minimum_required(VERSION 3.16)
project(phone_book LANGUAGES CXX)

add_executable(phone-book
    src/main.cpp
    src/ConsoleApp.cpp
    src/Contact.cpp
    src/ContactService.cpp
    src/ContactValidator.cpp
    src/FileContactRepository.cpp
    src/Text.cpp
)
target_compile_features(phone-book PRIVATE cxx_std_20)
set_target_properties(phone-book PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(phone-book PRIVATE /W4 /utf-8)
else()
    target_compile_options(phone-book PRIVATE -Wall -Wextra -Wpedantic)
endif()
