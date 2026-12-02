cmake_minimum_required(VERSION 3.16)
project(Juego LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Desactivar compilación extra de GLFW para agilizar
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(external/glfw-3.5.1)

add_executable(Juego
    src/main.cpp
    external/glad/src/glad.c
)

target_include_directories(Juego PRIVATE
    src
    external
    external/glad/include
    external/glfw-3.5.1/include
)

target_link_libraries(Juego PRIVATE glfw)

if(WIN32)
    target_link_libraries(Juego PRIVATE opengl32)
endif()

add_custom_command(TARGET Juego POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/shaders"
            "$<TARGET_FILE_DIR:Juego>/shaders"
)