cmake_minimum_required(VERSION 3.20)
project(npp_raylib_example LANGUAGES CXX)

# The example uses system-installed raylib and the npp_embed static library
# produced by the N++ build. Install raylib first (see README.md).
find_package(raylib CONFIG QUIET)
if(NOT raylib_FOUND)
  find_path(RAYLIB_INCLUDE_DIR raylib.h REQUIRED)
  find_library(RAYLIB_LIBRARY raylib REQUIRED)
endif()

find_path(NPP_EMBED_INCLUDE npp_embed.h REQUIRED)
find_library(NPP_EMBED_LIBRARY npp_embed REQUIRED)

add_executable(raylib_script_host main.cpp)
target_compile_features(raylib_script_host PRIVATE cxx_std_17)
target_include_directories(raylib_script_host PRIVATE ${NPP_EMBED_INCLUDE})
target_link_libraries(raylib_script_host PRIVATE ${NPP_EMBED_LIBRARY})
if(raylib_FOUND)
  target_link_libraries(raylib_script_host PRIVATE raylib)
else()
  target_include_directories(raylib_script_host PRIVATE ${RAYLIB_INCLUDE_DIR})
  target_link_libraries(raylib_script_host PRIVATE ${RAYLIB_LIBRARY})
endif()
