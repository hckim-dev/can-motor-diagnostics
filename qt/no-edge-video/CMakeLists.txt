cmake_minimum_required(VERSION 3.19)
project(QtDemoCapture LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Widgets Test)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(dashboard "${CMAKE_CURRENT_SOURCE_DIR}/..")
qt_add_executable(qt_demo_capture capture.cpp
    "${dashboard}/mainwindow.cpp"
    "${dashboard}/mainwindow.h"
    "${dashboard}/mainwindow.ui"
    "${dashboard}/rpmplot.cpp"
    "${dashboard}/rpmplot.h"
    "${dashboard}/observedstate.cpp"
    "${dashboard}/observedstate.h"
    "${dashboard}/tcpobserver.cpp"
    "${dashboard}/tcpobserver.h"
    "${dashboard}/offline.qrc"
)
target_include_directories(qt_demo_capture PRIVATE "${dashboard}")
target_link_libraries(qt_demo_capture PRIVATE Qt6::Widgets Qt6::Network Qt6::Test)
