#pragma once

// Tile blockers (#166 step 3; owner, 2026-11-23: "Sure, let's go ahead with step 3"): how tall a tile's obstacle stands
// over its flat no-walk footprint - a column drawn in the model, a hole in the walkmesh's floor. Measured on the tile
// model's own drawn triangles (tools/data/floatdisk/mdlmesh.cpp --columns, at build time): only the geometry standing on
// the footprint, or rising from it - never an arch's span or a ceiling floating above it (owner: "it's a column
// connected to the wall by an arch"). This file only decides.

#include <vector>

namespace data {

// A drawn triangle; `see_through`: its mesh is drawn see-through - its transparencyhint above 0, or its texture's alpha
// cutting it out (tools/data/tile_bounds.js; 2026-11-24's count of what the tile models over the footprints draw so:
// tree foliage, bushes, ferns, grass cards, ivy, chains, ropes, nets, grates, a cage, rails, fences, water, glass,
// runes).
struct ColumnTri {
  float a[3], b[3], c[3];
  bool see_through = false;
};

// A footprint: its bounding rectangle and its floor, and (`shape`) the walkmesh faces it is made of, (x, y) x 3 a face
// in the same space - empty: the rectangle itself.
struct Footprint {
  float x0 = 0, x1 = 0, y0 = 0, y1 = 0, floor_z = 0;
  std::vector<float> shape;
};

// A triangle counts when its centroid lies over the footprint: at least kColumnMargin in from its rectangle's edge (so
// the wall a column stands against, and the floor round it, don't), and within kShapeSlack of the footprint's own
// shape (fix, 2026-11-24: the rectangle alone took in the stone block beside tic01_o06_01's diamond-shaped pit, 25 cm
// and more off the diamond; a planter's rim round a tree, 10-15 cm off its octagon in tcn01_p04_01, still counts).
// A see-through piece - triangles joined by their shared corners, most of them see-through - reaching more than
// kColumnSunk below the floor hangs into a pit and doesn't stand on it (fix, 2026-11-24: the pit's chain, from 1.4 m
// down in it to its ceiling fitting at 7 m, made a 7 m box). A solid one stands: the solid pieces that reach that far
// down are a dock's planks and posts in the water, a canal's rim, a well's - cover above the floor (2026-11-24's count:
// 138 footprints with a piece that far down, 17 of them see-through - chains, ropes, water). From the floor up, in
// order of their lowest points, one triangle joins while its lowest point is within kColumnGap of the top so far - the
// column's shaft, the capital on it, the arch springing from it - and the first that starts higher, and every one after
// it, doesn't: something floating over the footprint.
constexpr float kColumnMargin = 0.05f;
constexpr float kShapeSlack = 0.2f;
constexpr float kColumnGap = 0.25f;
constexpr float kColumnSunk = 0.75f;

// The top of what stands on the footprint: its floor when nothing does.
float StandingTop(const std::vector<ColumnTri>& tris, const Footprint& at);
inline float StandingTop(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z) {
  return StandingTop(tris, Footprint{x0, x1, y0, y1, floor_z, {}});
}

// The see-through check (owner, 2026-11-24: "Go with your picks" - a box that is mostly gaps - bars, railings, grates,
// an open fence - dropped, a solid one kept): how much of the box's sides what stands on the footprint fills, seen
// square to them - its silhouette along x (on the box's y-z face) and along y (on its x-z face), each the share of a
// kCoverGrid x kCoverGrid grid of points over the face, from the floor to `top`, that a triangle covers. out[0] along x,
// out[1] along y; 0 when nothing stands there. out[2], out[3]: each silhouette's solidity - within its own extent,
// each grid row's and column's covered share from its first covered point to its last, the rows' mean and the
// columns' mean, the lower (bars low, a small solid thing in a big box high). The count only (2026-11-24).
constexpr int kCoverGrid = 24;
void SideCoverage(const std::vector<ColumnTri>& tris, const Footprint& at, float top, float out[4]);

// The finer fit (owner, 2026-11-24: "See through: B"): a tile box split into plan cells and height bands, a cell kept
// where the model's own geometry fills it, the kept ones merged back into as few boxes as can be. Bars and railings
// leave the cells nothing (or their frame; the tight fallback, below, boxes a bar at its own width), a thin figure on a
// wide base keeps its shape, a column stays one box.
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
// The tight fallback's (below, after MergeCells).
constexpr float kSolidFill = 1.0f / (kFitRays * kFitRays);
constexpr float kSolidDepth = 0.02f;
constexpr float kSolidMost = 0.75f;
constexpr float kSolidCovered = 0.75f;
constexpr float kSolidStack = 2.0f;
constexpr float kSolidTouch = 0.02f;
constexpr float kPlaneCos = 0.985f;
constexpr float kPlaneGap = 0.01f;

struct FitParams {
  float fill = kFitFill;
  float plan_cell = kFitPlanCell;
  float band = kFitBand;
  float whole = kFitWhole;
  float solid_fill = kSolidFill;
  float solid_depth = kSolidDepth;
  float solid_most = kSolidMost;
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

// The tight fallback (fix, 2026-11-24 - a bug in the decided design: B keeps "a solid one", and "a thin figure on a
// wide base keeps its shape"): the cells' fill drops a narrow solid thing - a tree's trunk or a sapling, a cactus, a
// post, a bed post - a fifth to two-fifths of a cell wide or straddling two cells (the 0.99.137 table dropped 122
// footprints whole, 56 of them trees and 13 cacti, and the cells cut the trunk in 410 of the 535 kept footprints with
// a tree's bark on them). Where the kept cells leave such a thing out, it's boxed at its own extent:
// - The pieces: what stands on the footprint, its see-through triangles set aside (ColumnTri::see_through - the
//   material's evidence: a transparencyhint above 0, or a texture whose alpha cuts it out - tree foliage, ferns, grass
//   cards, grates, rails, chains: tools/data/tile_bounds.js), joined by their shared corners.
// - Solid, the geometry's evidence (SolidPiece): a piece whose faces lie in three planes or more and that is
//   kSolidDepth deep or more (its least extent along its own faces' normals) - a trunk, a post, a cactus's stem, a
//   trunk drawn as its front half; a sheet (one plane, a two-sided one's back faces in it), a fold, a corner of two
//   sheets or two crossed (two planes), or a slat thinner than kSolidDepth isn't. A plane: normals within kPlaneCos,
//   kPlaneGap apart.
// - Its sections: at kFitRays heights a band, the segments its triangles cut, those within kSolidTouch of each other
//   one section (a trunk's ring, a stem, a branch, across a crack in the bark). One wider than kSolidMost either way is
//   the cells' to fit (an arch's span, a wall: a solid thing that wide fills its cells), set aside; a band's sections
//   that overlap are one box at their extent, from the lowest height to the highest, half a slice either way and never
//   past the piece's own bottom or top, nor the footprint's rectangle.
// - Kept where the kept cells cover less than kSolidCovered of it and the cells under it have real fill - kSolidFill,
//   one of a cell's rays blocked (2026-11-24's count: at 0.15, four bed posts, a cactus and a sapling stayed dropped,
//   their cells' fill 1/8 and 1/16; at 1/16 none did, 28 boxes fewer than with no gate at all).
// - Stacked: on the piece's box in the band under it, one box while their union is at most kSolidStack times the
//   smaller (a trunk narrowing up stays one box; one carrying a crossbar or a branch keeps its own width under it).
// - A bar is a solid thing too: one the rays meet is boxed at its own few centimetres; sight still passes between bars,
//   the gaps never boxed. Most of the game's bars, rails, grates and cages are see-through by their material anyway.
// - The widths (2026-11-24's count): kSolidDepth 2 cm (the desert's cacti are clumps of stems 2-5 cm thick, saplings
//   4-6 cm; 4 cm changed 6 boxes in 15,332), kSolidMost 0.75 m (1.5 m: 428 boxes more, rocks' open shells and hollow
//   logs as boxes their cells saw mostly gaps in).

// The fit's count (2026-11-24): the pieces left out hanging into a pit, the tight fallback's band boxes kept, and the
// boxes they made.
struct FitCount {
  int sunk = 0, solid = 0, solid_boxes = 0;
};

// The whole fit of a footprint: what stands on it (as StandingTop), its cells' fills kept at `fill` or more, merged,
// and the narrow solids the cells left out (the tight fallback). `top` (optional): StandingTop's. `fills` (optional):
// every cell's fill (the count). `count` (optional): FitCount's.
std::vector<FitBox> FitFootprint(const std::vector<ColumnTri>& tris, const Footprint& at, const FitParams& params = {},
                                 float* top = nullptr, std::vector<float>* fills = nullptr, FitCount* count = nullptr);
inline std::vector<FitBox> FitFootprint(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1,
                                        float floor_z, const FitParams& params = {}) {
  return FitFootprint(tris, Footprint{x0, x1, y0, y1, floor_z, {}}, params);
}

}  // namespace data
