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
)
target_include_directories(artlab_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(artlab_ui PUBLIC artlab_core Qt6::Widgets)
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
