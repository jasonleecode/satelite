cmake_minimum_required(VERSION 3.16)
project(SatelliteViz VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets)

add_executable(SatelliteViz
    main.cpp
    earthwidget.h
    earthwidget.cpp
)

target_link_libraries(SatelliteViz PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)

target_compile_options(SatelliteViz PRIVATE -O2)
