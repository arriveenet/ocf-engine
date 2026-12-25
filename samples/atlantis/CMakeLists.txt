cmake_minimum_required(VERSION 3.20)
project(atlantis LANGUAGES CXX)

set(TARGET atlantis)

# ==================================================================================================
# Sources and headers
# ==================================================================================================
set(HDRS
    AtlantisScene.h
    FishMeshData.h
    FishRenderer.h
    FishSimulation.h
)

set(SRCS
    AtlantisScene.cpp
    FishMeshData.cpp
    FishRenderer.cpp
    FishSimulation.cpp
    main.cpp
)

# ==================================================================================================
#  Includes & target definition
# ==================================================================================================
add_executable(${TARGET} ${HDRS} ${SRCS})

set_target_properties(${TARGET} PROPERTIES OUTPUT_NAME ocf_atlantis FOLDER Samples)

target_link_libraries(${TARGET} PRIVATE ocfengine)

# ==================================================================================================
# Compiler flags
# ==================================================================================================
if (MSVC)
    set(COMPILER_FLAGS /W3 /utf-8)
else()
    set(COMPILER_FLAGS -Wall)
endif()

target_compile_options(${TARGET} PRIVATE ${COMPILER_FLAGS})
