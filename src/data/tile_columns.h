#pragma once

// Tile blockers (#166 step 3; owner, 2026-11-23: "Sure, let's go ahead with step 3"): how tall a tile's obstacle stands
// over its flat no-walk footprint - a column drawn in the model, a hole in the walkmesh's floor. Measured on the tile
// model's own drawn triangles (tools/data/floatdisk/mdlmesh.cpp --columns, at build time): only the geometry standing on
// the footprint, or rising from it - never an arch's span or a ceiling floating above it (owner: "it's a column
// connected to the wall by an arch"). This file only decides.

#include <vector>

namespace data {

struct ColumnTri {
  float a[3], b[3], c[3];
};

// A triangle counts when its centroid lies over the footprint shrunk by kColumnMargin (so the wall a column stands
// against, and the floor round it, don't); from the floor up, in order of their lowest points, one joins while its
// lowest point is within kColumnGap of the top so far - the column's shaft, the capital on it, the arch springing from
// it - and the first that starts higher, and every one after it, doesn't: something floating over the footprint.
constexpr float kColumnMargin = 0.05f;
constexpr float kColumnGap = 0.25f;

// The top of what stands on the footprint (x0..x1, y0..y1 at `floor_z`): `floor_z` when nothing does.
float StandingTop(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z);

// The see-through check (owner, 2026-11-24: "Go with your picks" - a box that is mostly gaps - bars, railings, grates,
// an open fence - dropped, a solid one kept): how much of the box's sides what stands on the footprint fills, seen
// square to them - its silhouette along x (on the box's y-z face) and along y (on its x-z face), each the share of a
// kCoverGrid x kCoverGrid grid of points over the face, from the floor to `top`, that a triangle covers. out[0] along x,
// out[1] along y; 0 when nothing stands there. out[2], out[3]: each silhouette's solidity - within its own extent,
// each grid row's and column's covered share from its first covered point to its last, the rows' mean and the
// columns' mean, the lower (bars low, a small solid thing in a big box high). The count only (2026-11-24).
constexpr int kCoverGrid = 24;
void SideCoverage(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z, float top,
                  float out[4]);

}  // namespace data
