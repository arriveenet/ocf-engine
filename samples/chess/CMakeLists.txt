cmake_minimum_required(VERSION 3.20)
project(chess LANGUAGES CXX)

set(TARGET chess)

# ==================================================================================================
# Sources and headers
# ==================================================================================================
set(HDRS
    ChessGame.h
    ChessMeshData.h
    ChessRenderer.h
    ChessScene.h
    MarbleTexture.h
)

set(SRCS
    ChessGame.cpp
    ChessMeshData.cpp
    ChessRenderer.cpp
    ChessScene.cpp
    MarbleTexture.cpp
    main.cpp
)

# ==================================================================================================
#  Includes & target definition
# ==================================================================================================
add_executable(${TARGET} ${HDRS} ${SRCS})

set_target_properties(${TARGET} PROPERTIES OUTPUT_NAME ocf_chess FOLDER Samples)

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
