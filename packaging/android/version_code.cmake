# Código de versão do Android (inteiro que só cresce): maior×10000 + menor×100 + correção.
# Em CMake: include(version_code.cmake) e artlab_android_version_code(<versão> <variável>).
# Como script: cmake -DVERSION=<x.y.z> -P version_code.cmake imprime "versionCode=<n>".
function(artlab_android_version_code version out)
    if(NOT version MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
        message(FATAL_ERROR "Versão \"${version}\" não é x.y.z.")
    endif()
    set(major "${CMAKE_MATCH_1}")
    set(minor "${CMAKE_MATCH_2}")
    set(patch "${CMAKE_MATCH_3}")
    if(minor GREATER 99 OR patch GREATER 99)
        message(FATAL_ERROR "Versão \"${version}\": menor e correção vão até 99 no Android.")
    endif()
    math(EXPR code "${major} * 10000 + ${minor} * 100 + ${patch}")
    set(${out} "${code}" PARENT_SCOPE)
endfunction()

if(CMAKE_SCRIPT_MODE_FILE AND DEFINED VERSION)
    artlab_android_version_code("${VERSION}" code)
    message("versionCode=${code}")
endif()
