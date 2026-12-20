add_library(artlab_ui STATIC
    CanvasView.cpp
    Fonts.cpp
    Theme.cpp
    Effects.cpp
    ThemeManager.cpp
    ThemeWidgets.cpp
    PreferencesDialog.cpp
    StartupOptions.cpp
    ExportDialog.cpp
    SliceDialog.cpp
    ColorSwatches.cpp
    MainWindow.cpp
    LayersPanel.cpp
    NewSpriteDialog.cpp
    PalettePanel.cpp
    PreviewPanel.cpp
    TimelinePanel.cpp
    ToolOptionsPanel.cpp
    UiMode.cpp
    TouchGestures.cpp
    TouchLayout.cpp
    TouchShell.cpp
    TouchColorDialog.cpp
    DialogPresentation.cpp
    LicensesDialog.cpp
    CanvasSizeDialog.cpp
    SpriteSizeDialog.cpp
    SpriteSlicesDialog.cpp
    TilesetPanel.cpp
    TilemapDialogs.cpp
    PaletteVariantsDialog.cpp
    TagDialog.cpp
    OutlineDialog.cpp
    RampDialog.cpp
    Shortcuts.cpp
    ShortcutsDialog.cpp
    ReplaceColorDialog.cpp
    RotateDialog.cpp
    LospecFetcher.cpp
    LospecDialog.cpp
    ApiKeyStore.cpp
    PixelLabClient.cpp
    StudioWidgets.cpp
    SkeletonEditor.cpp
    AnimationStudio.cpp
)
target_include_directories(artlab_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(artlab_ui PUBLIC artlab_core Qt6::Widgets Qt6::Network)
# Cofre de senhas do sistema para a chave do PixelLab (ApiKeyStore).
target_link_libraries(artlab_ui PRIVATE qtkeychain)
# Versão única do programa: vem do project() do CMake.
target_compile_definitions(artlab_ui PUBLIC ARTLAB_VERSION="${PROJECT_VERSION}")
artlab_warnings(artlab_ui)

# Fontes, pacotes de tema e ícone embutidos (":/fonts/...", ":/themes/<id>/...", ":/app/artlab.png").
file(GLOB_RECURSE ARTLAB_RESOURCE_FILES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/resources/app/*.png"
    "${CMAKE_SOURCE_DIR}/resources/fonts/*"
    "${CMAKE_SOURCE_DIR}/resources/themes/*")
qt_add_resources(artlab_ui "artlab_resources"
    PREFIX "/"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES ${ARTLAB_RESOURCE_FILES})

# Licenças embutidas (":/licenses/<arquivo>") para Ajuda › Licenças…. Mesma lista que src/app instala
# nos pacotes.
set(ARTLAB_LICENSE_SOURCES
    "${CMAKE_SOURCE_DIR}/packaging/licenses/TERCEIROS.txt"
    "${CMAKE_SOURCE_DIR}/packaging/licenses/LGPL-3.0.txt"
    "${CMAKE_SOURCE_DIR}/packaging/licenses/GPL-3.0.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-PixelifySans.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-Jacquard24.txt"
    "${CMAKE_SOURCE_DIR}/resources/fonts/OFL-JacquardaBastarda9.txt")
set(ARTLAB_LICENSE_COPIES)
foreach(license IN LISTS ARTLAB_LICENSE_SOURCES)
    get_filename_component(name "${license}" NAME)
    configure_file("${license}" "${CMAKE_CURRENT_BINARY_DIR}/licenses/${name}" COPYONLY)
    list(APPEND ARTLAB_LICENSE_COPIES "${CMAKE_CURRENT_BINARY_DIR}/licenses/${name}")
endforeach()
configure_file("${CMAKE_SOURCE_DIR}/third_party/miniz/LICENSE"
    "${CMAKE_CURRENT_BINARY_DIR}/licenses/miniz-LICENSE.txt" COPYONLY)
list(APPEND ARTLAB_LICENSE_COPIES "${CMAKE_CURRENT_BINARY_DIR}/licenses/miniz-LICENSE.txt")
configure_file("${CMAKE_SOURCE_DIR}/third_party/qtkeychain/COPYING"
    "${CMAKE_CURRENT_BINARY_DIR}/licenses/qtkeychain-LICENSE.txt" COPYONLY)
list(APPEND ARTLAB_LICENSE_COPIES "${CMAKE_CURRENT_BINARY_DIR}/licenses/qtkeychain-LICENSE.txt")
qt_add_resources(artlab_ui "artlab_licenses"
    PREFIX "/"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${ARTLAB_LICENSE_COPIES})
