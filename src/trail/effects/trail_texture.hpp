#pragma once

#include <vector>

// Procedural RGBA8 textures for trail rendering. Pure CPU pixel generation,
// separated from GL upload / draw logic so it can later be swapped for image files.
namespace trail_texture {

// Horizontal seamless streak pattern with transverse edge fade (RGBA, width*height*4 bytes).
// U (x) maps along the ribbon length, V (y) maps across the ribbon width.
std::vector<unsigned char> generate_ribbon(int width, int height);

// Radial soft disc: bright center fading to transparent edge, white RGB (RGBA).
// UV (0.5, 0.5) is the disc center.
std::vector<unsigned char> generate_particle(int width, int height);

} // namespace trail_texture
