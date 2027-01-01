cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Better_Build_Helper VERSION 1.0.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE include src)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

setup_geode_mod(${PROJECT_NAME})

#ily magic enum
CPMAddPackage("gh:Neargye/magic_enum@0.9.7")
target_link_libraries(${PROJECT_NAME} magic_enum::magic_enum)


#Regenerates Schema.gen.hpp in case an update has changed something
find_package(Python3 COMPONENTS Interpreter)
set(SCHEMA_SCRIPT ${CMAKE_SOURCE_DIR}/gen/schemagen.py)

if (Python3_Interpreter_FOUND)
    add_custom_target(schemagen ALL
        COMMAND ${Python3_EXECUTABLE} ${SCHEMA_SCRIPT}
        COMMENT "Generating Schema.gen.hpp"
        VERBATIM
    )
    add_dependencies(${PROJECT_NAME} schemagen)
else()
    message(STATUS "Python not found, using committed Schema.gen.hpp (cannot generate new schema)")
endif()