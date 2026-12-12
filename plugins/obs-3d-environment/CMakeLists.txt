cmake_minimum_required(VERSION 3.28...3.30)

add_library(obs-3d-environment MODULE)
add_library(OBS::obs-3d-environment ALIAS obs-3d-environment)
target_sources(obs-3d-environment PRIVATE environment.cpp)
target_link_libraries(obs-3d-environment PRIVATE OBS::libobs)
set_target_properties_obs(obs-3d-environment PROPERTIES FOLDER plugins PREFIX "")
