#pragma once

#include "Brush.h"
#include "Symmetry.h"

// Opções das ferramentas de desenho, como a interface as guarda.
struct ToolOptions
{
    BrushOptions brush;
    SymmetryOptions symmetry;
    bool shapeFilled = false;
    bool fillContiguous = true;
    int fillTolerance = 0; // 0–100

    bool operator==(const ToolOptions&) const = default;
};
