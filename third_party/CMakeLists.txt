add_library(miniz STATIC miniz/miniz.c)
target_include_directories(miniz PUBLIC miniz)
set_target_properties(miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)
