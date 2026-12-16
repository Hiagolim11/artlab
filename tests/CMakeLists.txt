# artlab_add_test(<nome> [UI]) cria tst_<nome> a partir de tst_<nome>.cpp
function(artlab_add_test name)
    cmake_parse_arguments(ARG "UI" "" "" ${ARGN})
    add_executable(tst_${name} tst_${name}.cpp)
    target_link_libraries(tst_${name} PRIVATE artlab_core Qt6::Test)
    if(ARG_UI)
        target_link_libraries(tst_${name} PRIVATE artlab_ui)
    endif()
    artlab_warnings(tst_${name})
    add_test(NAME ${name} COMMAND tst_${name})
endfunction()

artlab_add_test(smoke)
artlab_add_test(sprite)
