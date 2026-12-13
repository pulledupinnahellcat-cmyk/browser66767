cmake_minimum_required(VERSION 3.21)

project(Browser67 VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network)

qt_standard_project_setup()

qt_add_executable(browser67 WIN32
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/Store.cpp
    src/Store.h
    src/SearchClient.cpp
    src/SearchClient.h
)

qt_add_resources(browser67 "styles"
    PREFIX "/"
    BASE resources
    FILES resources/style.qss
)

target_include_directories(browser67 PRIVATE src)
target_link_libraries(browser67 PRIVATE Qt6::Widgets Qt6::Network)

if(MSVC)
    target_compile_options(browser67 PRIVATE /utf-8 /W3)
else()
    target_compile_options(browser67 PRIVATE -Wall -Wextra)
endif()

install(TARGETS browser67 RUNTIME DESTINATION .)
