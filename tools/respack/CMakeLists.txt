cmake_minimum_required(VERSION 3.20)
project(respack LANGUAGES CXX)

set(TARGET respack)

# ==================================================================================================
#  Includes & target definition
# ==================================================================================================
# Everything except main.cpp, so that the tests can link to it
add_library(${TARGET}_core STATIC
    Generator.cpp
    Generator.h
    ResourcePack.cpp
    ResourcePack.h
)
# engine is only for header-only parts such as ocf/core/Result.h. Do not link to ocfengine: its build
# runs respack, so that would be a circular dependency
target_include_directories(${TARGET}_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/engine
)

add_executable(${TARGET} main.cpp)
target_link_libraries(${TARGET} PRIVATE ${TARGET}_core)

set_target_properties(${TARGET}_core PROPERTIES FOLDER Tools)
set_target_properties(${TARGET} PROPERTIES OUTPUT_NAME respack FOLDER Tools)

# ==================================================================================================
# Compiler flags
# ==================================================================================================
if (MSVC)
    set(COMPILER_FLAGS /W3 /utf-8)
else()
    set(COMPILER_FLAGS -Wall)
endif()

target_compile_options(${TARGET}_core PRIVATE ${COMPILER_FLAGS})
target_compile_options(${TARGET} PRIVATE ${COMPILER_FLAGS})

# ==================================================================================================
# Sub-projects
# ==================================================================================================
add_subdirectory(test)
