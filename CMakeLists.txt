cmake_minimum_required(VERSION 3.20)
project(StudentProjectManagement LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(project_core src/project.cpp src/storage.cpp)
target_include_directories(project_core PUBLIC src)
