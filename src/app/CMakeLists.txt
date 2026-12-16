add_executable(artlab main.cpp)
target_link_libraries(artlab PRIVATE artlab_ui)
set_target_properties(artlab PROPERTIES WIN32_EXECUTABLE ON)
artlab_warnings(artlab)

if(WIN32)
    # Ícone do .exe e versão (Propriedades › Detalhes no Explorer).
    enable_language(RC)
    set(ARTLAB_ICO "${CMAKE_SOURCE_DIR}/resources/app/artlab.ico")
    configure_file(artlab.rc.in "${CMAKE_CURRENT_BINARY_DIR}/artlab.rc" @ONLY)
    target_sources(artlab PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/artlab.rc")
endif()
