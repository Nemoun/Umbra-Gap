#pragma once

#include <array>

namespace umbra {
enum class MeshKind { Box, Bevel, Crate, Column, Plinth, Vase };
enum class MaterialKind { Graybox, Marble, Limestone, Plaster, Brass, Steel, Timber, Glass, Charcoal, Uniform,
                          Porcelain, Leather };

inline constexpr std::array meshNames{"box", "bevel", "crate", "column", "plinth", "vase"};
inline constexpr std::array materialNames{"graybox", "marble", "limestone", "plaster", "brass", "steel", "timber",
                                           "glass", "charcoal", "uniform", "porcelain", "leather"};
}
