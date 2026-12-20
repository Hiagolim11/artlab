cmake_minimum_required(VERSION 3.25)
project(ArtLab VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

# Pastas de instalação. No Windows fica tudo na raiz da pasta do programa (artlab.exe ao lado das DLLs);
# o script de deploy do Qt lê estes valores. Vem antes do find_package(Qt6), que já cria os padrões (bin, lib).
if(WIN32)
    set(CMAKE_INSTALL_BINDIR "." CACHE PATH "Executáveis")
    set(CMAKE_INSTALL_LIBDIR "." CACHE PATH "Bibliotecas")
endif()
include(GNUInstallDirs)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Test)
if(UNIX AND NOT APPLE)
    find_package(Qt6 6.5 REQUIRED COMPONENTS DBus) # QtKeychain (KWallet e Secret Service)
endif()

enable_testing()

function(artlab_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

add_subdirectory(third_party)
add_subdirectory(src/core)
add_subdirectory(src/ui)
add_subdirectory(src/app)
add_subdirectory(tests)
