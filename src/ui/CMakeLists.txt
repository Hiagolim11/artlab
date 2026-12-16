add_library(artlab_ui STATIC
    CanvasView.cpp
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
)
target_include_directories(artlab_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(artlab_ui PUBLIC artlab_core Qt6::Widgets)
artlab_warnings(artlab_ui)
