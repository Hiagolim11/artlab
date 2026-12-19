#pragma once

#include "Brush.h"
#include "Gradient.h"
#include "Ink.h"
#include "Symmetry.h"

// Opções das ferramentas de desenho, como a interface as guarda.
struct ToolOptions
{
    BrushOptions brush;
    SymmetryOptions symmetry;
    bool shapeFilled = false;
    bool fillContiguous = true;
    int fillTolerance = 0; // 0–100
    Ink ink = Ink::Normal; // só o Lápis usa
    GradientShape gradientShape = GradientShape::Linear;   // Degradê
    GradientDither gradientDither = GradientDither::Bayer4; // Degradê

    bool operator==(const ToolOptions&) const = default;
};
