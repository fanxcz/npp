cmake_minimum_required(VERSION 3.20)
project(npp_godot_extension LANGUAGES CXX)

# This template is opt-in: it needs a godot-cpp checkout built for the same
# Godot 4.x version as the target editor. It is not part of the normal N++
# build and is not built by CI.
set(GODOT_CPP_DIR "" CACHE PATH "Path to a configured godot-cpp checkout")
if(NOT GODOT_CPP_DIR)
  message(FATAL_ERROR "Set -DGODOT_CPP_DIR=/path/to/godot-cpp")
endif()
if(NOT EXISTS "${GODOT_CPP_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "GODOT_CPP_DIR does not contain CMakeLists.txt")
endif()

find_path(NPP_EMBED_INCLUDE npp_embed.h REQUIRED)
find_library(NPP_EMBED_LIBRARY npp_embed REQUIRED)

add_subdirectory(${GODOT_CPP_DIR} ${CMAKE_BINARY_DIR}/godot-cpp)

add_library(npp_godot SHARED
  src/npp_godot.cpp
  src/register_types.cpp)
target_compile_features(npp_godot PRIVATE cxx_std_17)
target_include_directories(npp_godot PRIVATE
  ${NPP_EMBED_INCLUDE}
  ${GODOT_CPP_DIR}/include
  ${GODOT_CPP_DIR}/gen/include
  include)
target_link_libraries(npp_godot PRIVATE godot-cpp ${NPP_EMBED_LIBRARY})
set_target_properties(npp_godot PROPERTIES POSITION_INDEPENDENT_CODE ON)
