add_executable(artlab main.cpp)
target_link_libraries(artlab PRIVATE artlab_ui)
set_target_properties(artlab PROPERTIES WIN32_EXECUTABLE ON)
artlab_warnings(artlab)
