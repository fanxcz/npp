cmake_minimum_required(VERSION 3.20)
project(npp_embed_example C)

find_path(NPP_EMBED_INCLUDE npp_embed.h REQUIRED)
find_library(NPP_EMBED_LIBRARY npp_embed REQUIRED)

add_executable(embed_example main.cpp)
target_include_directories(embed_example PRIVATE ${NPP_EMBED_INCLUDE})
target_link_libraries(embed_example PRIVATE ${NPP_EMBED_LIBRARY})
set_target_properties(embed_example PROPERTIES CXX_STANDARD 17)
