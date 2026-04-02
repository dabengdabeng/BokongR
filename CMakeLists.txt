cmake_minimum_required(VERSION 3.16)
project(BokongR LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql)

add_executable(BokongR
    src/main.cpp
    src/core/defs.h
    src/core/frame.h
    src/core/frame.cpp
    src/network/netclient.h
    src/network/netclient.cpp
    src/database/databasemanager.h
    src/database/databasemanager.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
)

target_include_directories(BokongR PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(BokongR PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Sql
)
