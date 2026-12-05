cmake_minimum_required(VERSION 3.16)
project(FileParserDemo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Concurrent)

add_executable(FileParserDemo
    main.cpp
    mainwindow.cpp
    mainwindow.h
    fileparser.cpp
    fileparser.h
)

target_link_libraries(FileParserDemo PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Concurrent
)
