#include <math.h>

#include <vector>

#include "check.h"
#include "data/tile_columns.h"

using namespace data;

namespace {
bool Near(float a, float b) { return fabsf(a - b) < 0.02f; }
ColumnTri Tri(const float a[3], const float b[3], const float c[3]) {
  ColumnTri t;
  for (int k = 0; k < 3; ++k) {
    t.a[k] = a[k];
    t.b[k] = b[k];
    t.c[k] = c[k];
  }
  return t;
}
// A closed box's twelve triangles.
void Solid(std::vector<ColumnTri>* out, float x0, float x1, float y0, float y1, float z0, float z1) {
  const float p[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
                         {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
  const int f[12][3] = {{0, 1, 2}, {0, 2, 3}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4},
                        {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
  for (const auto& t : f) out->push_back(Tri(p[t[0]], p[t[1]], p[t[2]]));
}
// One open sheet: a vertical quad at y, x0..x1, z0..z1.
void Sheet(std::vector<ColumnTri>* out, float y, float x0, float x1, float z0, float z1) {
  const float a[3] = {x0, y, z0}, b[3] = {x1, y, z0}, c[3] = {x1, y, z1}, d[3] = {x0, y, z1};
  out->push_back(Tri(a, b, c));
  out->push_back(Tri(a, c, d));
}
std::vector<const ColumnTri*> Pointers(const std::vector<ColumnTri>& tris) {
  std::vector<const ColumnTri*> out;
  for (const ColumnTri& t : tris) out.push_back(&t);
  return out;
}
}  // namespace

// The finer fit (owner, 2026-11-24: "See through: B"): a cell's fill. Breaks caught: a solid's inside counted empty
// (rays meet its faces only at its sides), a thin bar filling its cell, an open sheet not filling the cells it's in, a
// cell beside a solid counted.
TEST(TileFitCellFills) {
  std::vector<ColumnTri> solid;
  Solid(&solid, 0.0f, 1.5f, 0.0f, 1.5f, 0.0f, 2.0f);  // 3 x 3 cells x 2 bands, all inside
  FitGrid g = FitGridFor(0.0f, 1.5f, 0.0f, 1.5f, 0.0f, 2.0f);
  CHECK_EQ(g.nx == 3 && g.ny == 3 && g.nz == 2, true);
  std::vector<float> fills = CellFills(Pointers(solid), g);
  bool all = true;
  for (float f : fills) all = all && f >= 0.99f;
  CHECK_EQ(all, true);
  // A bar 5 cm across in the middle cell: that cell barely filled, the others empty.
  std::vector<ColumnTri> bar;
  Solid(&bar, 0.725f, 0.775f, 0.725f, 0.775f, 0.0f, 2.0f);
  fills = CellFills(Pointers(bar), g);
  CHECK_EQ(fills[4] < kFitFill && fills[0] == 0.0f, true);
  // An open sheet across the grid at y 0.6 (the middle row of cells): those filled (seen along y), the rest not.
  std::vector<ColumnTri> sheet;
  Sheet(&sheet, 0.6f, 0.0f, 1.5f, 0.0f, 2.0f);
  fills = CellFills(Pointers(sheet), g);
  CHECK_EQ(fills[3] >= 0.99f && fills[4] >= 0.99f && fills[5] >= 0.99f, true);
  CHECK_EQ(fills[0] == 0.0f && fills[6] == 0.0f, true);
  // A solid beside the grid: nothing inside it.
  std::vector<ColumnTri> beside;
  Solid(&beside, 1.6f, 2.0f, 0.0f, 1.5f, 0.0f, 2.0f);
  fills = CellFills(Pointers(beside), g);
  all = true;
  for (float f : fills) all = all && f == 0.0f;
  CHECK_EQ(all, true);
}

// The holes and the merge. Breaks caught: a hole between kept cells left out, an edge cell taken for a hole, a full
// block not one box, an L not two, the boxes' extents off, an empty grid giving one.
TEST(TileFitMerge) {
  FitGrid g = FitGridFor(0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 3.0f);  // 3 x 2 cells x 3 bands
  CHECK_EQ(g.nx == 3 && g.ny == 2 && g.nz == 3, true);
  const size_t n = static_cast<size_t>(g.nx) * g.ny * g.nz;
  std::vector<bool> kept(n, true);
  CHECK_EQ(MergeCells(kept, g).size(), static_cast<size_t>(1));
  const FitBox whole = MergeCells(kept, g)[0];
  CHECK_EQ(Near(whole.lo[0], 0.0f) && Near(whole.hi[0], 1.5f) && Near(whole.hi[1], 1.0f) && Near(whole.hi[2], 3.0f), true);
  // An L: the bottom band whole, the column above only at i = 0, j = 0.
  std::vector<bool> l(n, false);
  for (int j = 0; j < g.ny; ++j) {
    for (int i = 0; i < g.nx; ++i) l[static_cast<size_t>(j) * g.nx + i] = true;
  }
  for (int k = 1; k < g.nz; ++k) l[static_cast<size_t>(k) * g.nx * g.ny] = true;
  const std::vector<FitBox> boxes = MergeCells(l, g);
  CHECK_EQ(boxes.size(), static_cast<size_t>(2));
  CHECK_EQ(Near(boxes[0].hi[2], 1.0f) && Near(boxes[0].hi[0], 1.5f), true);
  CHECK_EQ(Near(boxes[1].lo[2], 1.0f) && Near(boxes[1].hi[2], 3.0f) && Near(boxes[1].hi[0], 0.5f) &&
               Near(boxes[1].hi[1], 0.5f), true);
  CHECK_EQ(MergeCells(std::vector<bool>(n, false), g).empty(), true);
  // A hole: the middle of three in a row (i = 1) left out, kept; an end left out stays out.
  std::vector<bool> row(n, false);
  row[0] = row[2] = true;
  CloseHoles(&row, g);
  CHECK_EQ(row[1], true);
  std::vector<bool> end(n, false);
  end[0] = end[1] = true;
  CloseHoles(&end, g);
  CHECK_EQ(end[2], false);
  std::vector<bool> one(n, false);  // one kept neighbour only: not a hole
  one[0] = true;
  CloseHoles(&one, g);
  CHECK_EQ(one[1], false);
}

// The whole fit. Breaks caught: a column not one box, bars kept, a cage's top rail lost, a statue's thin figure taken
// as wide as its base, a footprint with nothing on it boxed, a nearly solid block cut into pieces.
TEST(TileFitFootprints) {
  // (A footprint is the walkmesh's hole round the shape: a little wider than it.)
  std::vector<ColumnTri> column;
  Solid(&column, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 4.0f);
  std::vector<FitBox> fit = FitFootprint(column, -0.1f, 1.1f, -0.1f, 1.1f, 0.0f);
  CHECK_EQ(fit.size(), static_cast<size_t>(1));
  CHECK_EQ(fit.size() == 1 && Near(fit[0].hi[2], 4.0f) && Near(fit[0].hi[0], 1.1f), true);
  // A cage 2 x 2 m: bars 4 cm thick every 0.4 m round its sides, 2 m tall, and a solid top rail 0.25 m deep.
  std::vector<ColumnTri> cage;
  for (float s = 0.2f; s < 1.9f; s += 0.4f) {
    Solid(&cage, s, s + 0.04f, 0.1f, 0.14f, 0.0f, 2.0f);
    Solid(&cage, s, s + 0.04f, 1.86f, 1.9f, 0.0f, 2.0f);
    Solid(&cage, 0.1f, 0.14f, s, s + 0.04f, 0.0f, 2.0f);
    Solid(&cage, 1.86f, 1.9f, s, s + 0.04f, 0.0f, 2.0f);
  }
  fit = FitFootprint(cage, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f);
  CHECK_EQ(fit.empty(), true);  // bars only: all gaps
  Solid(&cage, 0.1f, 1.9f, 0.1f, 1.9f, 2.0f, 3.0f);  // its solid roof, a band thick
  fit = FitFootprint(cage, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f);
  bool low = false;
  for (const FitBox& b : fit) low = low || b.lo[2] < 1.9f;
  CHECK_EQ(!fit.empty() && !low, true);  // the roof kept, nothing under it
  // A statue: a plinth 2 x 2 m, 1 m tall, and a figure 0.5 x 0.5 m on it to 3 m.
  std::vector<ColumnTri> statue;
  Solid(&statue, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f, 1.0f);
  Solid(&statue, 0.75f, 1.25f, 0.75f, 1.25f, 1.0f, 3.0f);
  fit = FitFootprint(statue, -0.1f, 2.1f, -0.1f, 2.1f, 0.0f);
  bool plinth = false, figure = false;
  for (const FitBox& b : fit) {
    plinth = plinth || (Near(b.hi[2], 1.0f) && b.hi[0] - b.lo[0] >= 2.0f);
    figure = figure || (b.hi[2] > 2.9f && b.hi[0] - b.lo[0] <= 1.2f);
  }
  CHECK_EQ(plinth && figure, true);
  CHECK_EQ(FitFootprint({}, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  // Nearly solid - a block with one corner cell notched out of its top band: the box as it was (kFitWhole), one box.
  std::vector<ColumnTri> notched;
  Solid(&notched, 0.0f, 1.5f, 0.0f, 1.5f, 0.0f, 1.0f);
  Solid(&notched, 0.5f, 1.5f, 0.0f, 1.5f, 1.0f, 2.0f);
  Solid(&notched, 0.0f, 0.5f, 0.5f, 1.5f, 1.0f, 2.0f);
  fit = FitFootprint(notched, -0.1f, 1.6f, -0.1f, 1.6f, 0.0f);
  CHECK_EQ(fit.size(), static_cast<size_t>(1));
}
