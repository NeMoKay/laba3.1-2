cmake_minimum_required(VERSION 3.16)

project(qt_finder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(LAB_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/../include)

add_executable(qt_finder
    main.cpp
    FinderWindow.hpp
    FinderWindow.cpp
    ${LAB_INCLUDE}/Avl_tree.hpp
    ${LAB_INCLUDE}/VirtualFS.hpp
)

target_include_directories(qt_finder PRIVATE ${LAB_INCLUDE})
target_compile_definitions(qt_finder PRIVATE LAB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(qt_finder PRIVATE Qt6::Widgets)
