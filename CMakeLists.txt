cmake_minimum_required(VERSION 3.20)
project(StudentProjectManagement LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(project_core src/project.cpp src/storage.cpp)
target_include_directories(project_core PUBLIC src)

if(WIN32)
    add_executable(student_projects WIN32 src/main.cpp)
    target_compile_definitions(student_projects PRIVATE UNICODE _UNICODE)
    target_link_libraries(student_projects PRIVATE project_core user32 gdi32)
    if(MINGW)
        target_link_options(student_projects PRIVATE -municode)
    endif()
endif()
