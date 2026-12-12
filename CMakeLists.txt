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
    add_custom_target(copy_default_projects
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/projects.txt"
            "$<TARGET_FILE_DIR:student_projects>/default-projects.txt"
        VERBATIM
    )
    add_dependencies(student_projects copy_default_projects)
    if(MINGW)
        target_link_options(student_projects PRIVATE -municode)
    endif()
endif()

include(CTest)
if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/project_tests.cpp")
    add_executable(project_tests tests/project_tests.cpp)
    target_link_libraries(project_tests PRIVATE project_core)
    add_test(NAME project_tests COMMAND project_tests)
endif()

option(ENABLE_COVERAGE "Measure line coverage of the project library with GCC" OFF)
if(ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ENABLE_COVERAGE requires GCC.")
    endif()
    target_compile_options(project_core PRIVATE --coverage -O0)
    target_link_options(project_core INTERFACE --coverage)
endif()
