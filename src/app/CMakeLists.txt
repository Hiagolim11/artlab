if(ANDROID)
    # Caminhos do Android nas propriedades do alvo: a regra nova do Qt (pede JSON válido).
    qt_policy(SET QTP0002 NEW)
endif()
qt_add_executable(artlab main.cpp)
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

# Mac (ainda não publicado): pacote .app com o deploy do Qt (macdeployqt).
set_target_properties(artlab PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "ArtLab"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.hiagolim11.artlab"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")

if(ANDROID)
    # APK: o projeto Android (manifesto, ícones, Gradle) está em packaging/android.
    include("${CMAKE_SOURCE_DIR}/packaging/android/version_code.cmake")
    artlab_android_version_code("${PROJECT_VERSION}" ARTLAB_ANDROID_VERSION_CODE)
    set_target_properties(artlab PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/packaging/android"
        QT_ANDROID_PACKAGE_NAME "io.github.hiagolim11.artlab"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE "${ARTLAB_ANDROID_VERSION_CODE}"
        QT_ANDROID_MIN_SDK_VERSION 28
        QT_ANDROID_TARGET_SDK_VERSION 34)
    return()
endif()

# ---- Instalação (base do zip, do instalador e do AppImage) ----
install(TARGETS artlab
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION .)

set(ARTLAB_LICENSES
    "${CMAKE_SOURCE_DIR}/packaging/licenses/TERCEIROS.txt"
    "${CMAKE_SOURCE_DIR}/packaging/licenses/LGPL-3.0.txt"
    "${CMAKE_SOURCE_DIR}/packaging/licenses/GPL-3.0.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-PixelifySans.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-Jacquard24.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-JacquardaBastarda9.txt")
if(WIN32)
    set(ARTLAB_LICENSE_DIR "licenses")
else()
    set(ARTLAB_LICENSE_DIR "${CMAKE_INSTALL_DATAROOTDIR}/doc/artlab/licenses")
endif()
install(FILES ${ARTLAB_LICENSES} DESTINATION "${ARTLAB_LICENSE_DIR}")
install(FILES "${CMAKE_SOURCE_DIR}/third_party/miniz/LICENSE"
    DESTINATION "${ARTLAB_LICENSE_DIR}" RENAME "miniz-LICENSE.txt")

if(WIN32)
    # Runtime do Visual C++ junto do programa: o zip abre mesmo num Windows sem ele instalado.
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
    include(InstallRequiredSystemLibraries)
endif()

if(WIN32 OR APPLE)
    # Qt e plugins ao lado do programa (windeployqt / macdeployqt).
    qt_generate_deploy_app_script(TARGET artlab OUTPUT_SCRIPT ARTLAB_DEPLOY_SCRIPT NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT "${ARTLAB_DEPLOY_SCRIPT}")
elseif(UNIX)
    # Linux: o AppImage (packaging/linux/make-appimage.sh) traz o Qt; aqui só atalho e ícone.
    install(FILES "${CMAKE_SOURCE_DIR}/packaging/linux/artlab.desktop"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")
    install(FILES "${CMAKE_SOURCE_DIR}/resources/app/artlab.png"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/256x256/apps")
endif()
