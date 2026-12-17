add_library(artlab_core STATIC
    Palette.cpp
    Sprite.cpp
    NewSprite.cpp
    LineAlgorithms.cpp
    Composite.cpp
    Document.cpp
    PaintCommand.cpp
    StrokeSession.cpp
    PxaFormat.cpp
    ViewTransform.cpp
    Brush.cpp
    Symmetry.cpp
    PixelPerfect.cpp
    ShapeAlgorithms.cpp
    ShapeSession.cpp
    FloodFill.cpp
    SelectionCommand.cpp
    RegionOps.cpp
    FloatingSelection.cpp
    LayerOps.cpp
    PaletteOps.cpp
    FrameOps.cpp
    Onion.cpp
    Playback.cpp
    AnimationPlayer.cpp
    Export.cpp
    GifEncoder.cpp
    Import.cpp
    PaletteFiles.cpp
    Recovery.cpp
    FileIO.cpp
    CanvasOps.cpp
    Tags.cpp
)
target_include_directories(artlab_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(artlab_core PUBLIC Qt6::Core Qt6::Gui PRIVATE miniz)
artlab_warnings(artlab_core)
