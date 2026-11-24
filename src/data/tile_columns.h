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

// The finer fit (owner, 2026-11-24: "See through: B"): a tile box split into plan cells and height bands, a cell kept
// where the model's own geometry fills it, the kept ones merged back into as few boxes as can be. Bars and railings
// leave nothing (or their frame), a thin figure on a wide base keeps its shape, a column stays one box.
// - The grid: the footprint in plan cells about kFitPlanCell across (at most kFitMaxCells a side), bands about
//   kFitBand tall from the floor to the top (at most kFitMaxBands).
// - A cell's fill: kFitRays x kFitRays rays across it along x (and as many along y); a ray is blocked in the cell when
//   it meets a triangle inside the cell, or the cell's stretch of it lies inside the shape (between a pair of the
//   ray's crossings - a closed shape's inside; a ray with an odd count, an open sheet's, counts its crossings only).
//   The better of the two shares. Kept at kFitFill or more: cells come out mostly empty or mostly full (2026-11-24's
//   count: 18% of them between 0.3 and 0.7, where 61% of whole boxes were), the table moving little from 0.3 (13,280
//   boxes) to 0.5 (13,144) and a lot only past it (0.7: 10,447, 608 footprints gone) - 0.4 keeps a figure half a
//   cell wide that straddles two cells, and drops bars a few centimetres thick a third of a metre apart.
// - The resolution (the same count): cells half a metre across and bands a metre tall - a body's width and about the
//   spacing of the seven body points; at 0.3 m and 0.5 m the table grew to 36,171 boxes for the same cover.
// - Holes closed: a cell left out between two kept ones (along x, y or up) is kept - a column's inside, a gap of
//   one cell in a wall.
// - Whole: kept cells at kFitWhole of the box or more - it was solid all along: the box as it was, one box.
constexpr float kFitPlanCell = 0.5f;
constexpr float kFitBand = 1.0f;
constexpr int kFitMaxCells = 12;
constexpr int kFitMaxBands = 24;
constexpr int kFitRays = 4;
constexpr float kFitFill = 0.4f;
constexpr float kFitWhole = 0.85f;

struct FitParams {
  float fill = kFitFill;
  float plan_cell = kFitPlanCell;
  float band = kFitBand;
  float whole = kFitWhole;
};

struct FitGrid {
  int nx = 1, ny = 1, nz = 1;
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
};
FitGrid FitGridFor(float x0, float x1, float y0, float y1, float floor_z, float top, const FitParams& params = {});

// A cell left out between two kept ones along x, y or up: kept (one pass).
void CloseHoles(std::vector<bool>* kept, const FitGrid& grid);

// Each cell's fill (index (k * ny + j) * nx + i: i along x, j along y, k up), of the triangles given.
std::vector<float> CellFills(const std::vector<const ColumnTri*>& tris, const FitGrid& grid);

struct FitBox {
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
};
// The kept cells merged greedily into axis-aligned boxes: from each kept cell not yet taken, as far along x as cells
// are kept and free, then along y while the whole row is, then up while the whole slab is.
std::vector<FitBox> MergeCells(const std::vector<bool>& kept, const FitGrid& grid);

// The whole fit of a footprint: what stands on it (as StandingTop), its cells' fills kept at `fill` or more, merged.
// `top` (optional): StandingTop's. `fills` (optional): every cell's fill (the count).
std::vector<FitBox> FitFootprint(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1,
                                 float floor_z, const FitParams& params = {}, float* top = nullptr,
                                 std::vector<float>* fills = nullptr);

}  // namespace data
