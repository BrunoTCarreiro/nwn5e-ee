#pragma once

// Tile blockers (#166 step 3; owner, 2026-11-23: "Sure, let's go ahead with step 3", after "it's a column connected to
// the wall by an arch"): a tile's obstacle that its walkmesh draws only as a flat no-walk hole in the floor - a column,
// a statue's plinth - so the engine's sight passes over it; nwn5e's own sight test gets a box for it. The boxes come
// from data\tile_bounds.txt (made at build time: tools/data/tile_bounds.js - each footprint, and how tall the model's
// geometry standing on it rises, data/tile_columns.h), in the tile's own space; placed here by the tile's grid spot,
// its turn and its height. This file only decides.

#include <string>

#include "rules/cover_objects.h"

namespace rules {

// One line of data\tile_bounds.txt - "<tile model> <x0> <x1> <y0> <y1> <z0> <z1>" (tile space, metres) - read; false for
// a comment ("#"), an empty line or a bad one (too short, inside out, lower than kCoverMinHeight).
bool ParseTileBoundsLine(const std::string& line, std::string* model, ModelBounds* bounds);

// A footprint (x0..x1, y0..y1, its floor z0) and the top of what stands on it -> its box in tile space; false when it
// stands less than kCoverMinHeight over the floor (no blocker).
bool FootprintBox(float x0, float x1, float y0, float y1, float floor_z, float top, ModelBounds* out);

// A tile-space point turned `orientation` quarter turns anticlockwise (an .are's Tile_Orientation, as the engine turns
// the tile's model and walkmesh), then moved to the tile's centre (cx, cy) at its height z.
void TilePoint(float x, float y, float z, int orientation, float cx, float cy, float tz, float out[3]);

// A tile-space box placed in the area: turned by quarter turns it stays square to the axes.
ObjectBox TileBox(const ModelBounds& bounds, int orientation, float cx, float cy, float tz);

}  // namespace rules
