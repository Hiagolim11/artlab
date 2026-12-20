add_library(artlab_core STATIC
    Palette.cpp
    Sprite.cpp
    NewSprite.cpp
    LineAlgorithms.cpp
    Composite.cpp
    Blend.cpp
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
    Reference.cpp
    PaletteOps.cpp
    FrameOps.cpp
    Gradient.cpp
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
    PaletteVariants.cpp
    SpriteSlices.cpp
    Tilemap.cpp
    TilemapOps.cpp
    GodotExport.cpp
    Tags.cpp
    Ink.cpp
    Outline.cpp
    ColorRamp.cpp
    Rotate.cpp
    ColorReplace.cpp
    SelectionShapes.cpp
    Lospec.cpp
    PixelLab.cpp
    PromptTranslate.cpp
    StudioOps.cpp
    Skeleton.cpp
)
target_include_directories(artlab_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(artlab_core PUBLIC Qt6::Core Qt6::Gui PRIVATE miniz)
artlab_warnings(artlab_core)

# Glossário do tradutor português → inglês do Estúdio (":/studio/glossario_pt_en.tsv").
qt_add_resources(artlab_core "artlab_core_resources"
    PREFIX "/"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES "${CMAKE_SOURCE_DIR}/resources/studio/glossario_pt_en.tsv")
