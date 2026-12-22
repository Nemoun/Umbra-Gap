#pragma once

#include "../math/Vec3.hpp"

#include <array>

namespace umbra {
enum class MeshKind { Box, Bevel, Crate, Column, Plinth, Vase, Arch, Lamppost, Shade, Lantern, Jacket, Cap, Hood, Gable, Cypress, Sleeve, Rosette, Opal, Escutcheon, Workbench, OpticHousing, OpticLens, Bell, BellRibbon, GlassShard, ImpactRing, BrokenBulb };
enum class MaterialKind { Graybox, Marble, Limestone, Plaster, Brass, Steel, Timber, Glass, Charcoal, Uniform,
                          Porcelain, Leather, Slate, Yew, Sandstone, Amber, Scarf, TealPanel, Canvas, ExhibitLabel, FreightLabel, SatinBrass,
                          NightTile, NightPanel, NightWood, GalleryTile, CourtyardGround, GalleryAshlar, WorkshopPlanks, LoadingSlab, GardenPath };

enum class LookSurface { Default, Floor, Wall, Roof, Wood, Hedge, Trim, Stripe, Lantern, Control, RegionalMaterial };
inline constexpr std::array lookSurfaceNames{"default", "floor", "wall", "roof", "wood", "hedge", "trim",
                                              "stripe", "lantern", "control", "regional-material"};

enum class Environment { Garden, Gallery, Studio, Freight };
inline constexpr std::array environmentNames{"garden", "gallery", "studio", "freight"};

struct RegionLook {
    Vec3 ambient;
    float ambientStrength;
    Vec3 zenith;
    Vec3 horizon;
    Vec3 ground;
    Vec3 fog;
    float fogDensity;
    float exposure;
    float saturation;
    float bloom;
    std::array<Vec3, 4> palette; // architecture, walkway, fittings, secondary
    Environment environment = Environment::Gallery;
    Environment nextEnvironment = Environment::Gallery;
    float environmentMix = 0.0f;
    Vec3 balance{.5f,.5f,.5f};
    float contrast = 0;
};

inline constexpr std::array meshNames{"box", "bevel", "crate", "column", "plinth", "vase", "arch", "lamppost", "shade", "lantern", "jacket", "cap", "hood", "gable", "cypress", "sleeve", "rosette", "opal", "escutcheon", "workbench", "optic-housing", "optic-lens", "bell", "bell-ribbon", "glass-shard", "impact-ring", "broken-bulb"};
inline constexpr std::array materialNames{"graybox", "marble", "limestone", "plaster", "brass", "steel", "timber",
                                           "glass", "charcoal", "uniform", "porcelain", "leather", "slate", "yew", "sandstone", "amber", "scarf", "teal-panel", "canvas", "exhibit-label", "freight-label", "satin-brass",
                                           "night-tile", "night-panel", "night-wood", "gallery-tile", "courtyard-ground", "gallery-ashlar",
                                           "workshop-planks", "loading-slab", "garden-path"};
}
