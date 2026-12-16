# Confere se a tag de release é "v" + a versão do project() do CMake.
# Uso: cmake -DTAG=<tag> [-DVERSION=<versão>] -P packaging/check_version.cmake
# Sem VERSION, lê a versão do CMakeLists.txt da raiz.
if(NOT DEFINED TAG)
    message(FATAL_ERROR "Uso: cmake -DTAG=<tag> [-DVERSION=<versão>] -P check_version.cmake")
endif()
if(NOT DEFINED VERSION)
    file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../CMakeLists.txt" project_line REGEX "^project\\(ArtLab VERSION ")
    string(REGEX MATCH "VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)" _ "${project_line}")
    set(VERSION "${CMAKE_MATCH_1}")
    if(VERSION STREQUAL "")
        message(FATAL_ERROR "Não achei a versão no CMakeLists.txt.")
    endif()
endif()
if(NOT TAG STREQUAL "v${VERSION}")
    message(FATAL_ERROR "A tag ${TAG} não bate com a versão do projeto ${VERSION}.")
endif()
message(STATUS "A tag ${TAG} confere com a versão ${VERSION}.")
