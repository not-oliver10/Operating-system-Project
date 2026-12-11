cmake_minimum_required(VERSION 3.16)
project(QtTaskManager VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(QtTaskManager WIN32 main.cpp)

target_link_libraries(QtTaskManager PRIVATE Qt6::Widgets shell32)
