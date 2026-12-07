#pragma once

#include <array>

namespace umbra {
enum class MeshKind { Box, Bevel, Crate, Column, Plinth, Vase, Arch, Lamppost, Shade, Lantern, Jacket, Cap, Hood, Gable, Cypress, Sleeve, Rosette, Opal, Escutcheon };
enum class MaterialKind { Graybox, Marble, Limestone, Plaster, Brass, Steel, Timber, Glass, Charcoal, Uniform,
                          Porcelain, Leather, Slate, Yew, Sandstone, Amber, Scarf };

inline constexpr std::array meshNames{"box", "bevel", "crate", "column", "plinth", "vase", "arch", "lamppost", "shade", "lantern", "jacket", "cap", "hood", "gable", "cypress", "sleeve", "rosette", "opal", "escutcheon"};
inline constexpr std::array materialNames{"graybox", "marble", "limestone", "plaster", "brass", "steel", "timber",
                                           "glass", "charcoal", "uniform", "porcelain", "leather", "slate", "yew", "sandstone", "amber", "scarf"};
}
