#include <math.h>

#include <string>
#include <vector>

#include "check.h"
#include "data/tile_columns.h"
#include "rules/tile_boxes.h"

using namespace rules;

namespace {
bool Near(float a, float b) { return fabsf(a - b) < 0.01f; }
data::ColumnTri Tri(float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2) {
  data::ColumnTri t;
  t.a[0] = x0; t.a[1] = y0; t.a[2] = z0;
  t.b[0] = x1; t.b[1] = y1; t.b[2] = z1;
  t.c[0] = x2; t.c[1] = y2; t.c[2] = z2;
  return t;
}
// A vertical quad's two triangles, from (x, y0) to (x, y1), z0..z1.
void Wall(std::vector<data::ColumnTri>* out, float x, float y0, float y1, float z0, float z1) {
  out->push_back(Tri(x, y0, z0, x, y1, z0, x, y1, z1));
  out->push_back(Tri(x, y0, z0, x, y1, z1, x, y0, z1));
}
}  // namespace

// #166 step 3 (owner, 2026-11-23: "it's a column connected to the wall by an arch" - "Sure, let's go ahead with step
// 3"): how tall the geometry standing on a footprint rises. Breaks caught: the column's top missed, the arch it carries
// not joined to it, an arch floating over a low footprint taken for a column, the wall it stands against or the floor
// round it counted, the gap's edge off, nothing standing not the floor, the pieces taken as listed (not from the floor
// up), a lower piece lowering the top, a column beside it in y counted.
TEST(TileColumnStandsOnItsFootprint) {
  // The hall's wall column: a footprint x -5..-3.1, y -0.5..0.5 at the floor (z 0), against the wall at x = -5.
  std::vector<data::ColumnTri> tris;
  Wall(&tris, -4.6f, -0.4f, 0.4f, 0.0f, 3.0f);           // the shaft, 3 m
  Wall(&tris, -3.4f, -0.4f, 0.4f, 0.1f, 3.0f);
  Wall(&tris, -4.0f, -0.45f, 0.45f, 3.1f, 3.6f);         // the arch springing from it (0.1 m gap)
  Wall(&tris, -5.0f, -5.0f, 5.0f, 0.0f, 5.0f);           // the wall behind: its centroid on the footprint's edge
  tris.push_back(Tri(-5.0f, -5.0f, 0.0f, 5.0f, -5.0f, 0.0f, 5.0f, 5.0f, 0.0f));  // the floor, its centroid away
  CHECK_EQ(Near(data::StandingTop(tris, -5.0f, -3.1f, -0.5f, 0.5f, 0.0f), 3.6f), true);
  // A low planter (0.5 m) under an arch 3 m up: the arch floats over it.
  std::vector<data::ColumnTri> planter;
  Wall(&planter, 1.0f, -0.4f, 0.4f, 0.0f, 0.5f);
  Wall(&planter, 1.2f, -0.45f, 0.45f, 3.0f, 3.4f);
  CHECK_EQ(Near(data::StandingTop(planter, 0.6f, 1.6f, -0.5f, 0.5f, 0.0f), 0.5f), true);
  // The gap's edge: 0.25 m joins, 0.3 m doesn't.
  std::vector<data::ColumnTri> stack;
  Wall(&stack, 1.0f, -0.4f, 0.4f, 0.0f, 1.0f);
  Wall(&stack, 1.1f, -0.4f, 0.4f, 1.25f, 2.0f);
  CHECK_EQ(Near(data::StandingTop(stack, 0.6f, 1.6f, -0.5f, 0.5f, 0.0f), 2.0f), true);
  stack.pop_back();
  stack.pop_back();
  Wall(&stack, 1.1f, -0.4f, 0.4f, 1.3f, 2.0f);
  CHECK_EQ(Near(data::StandingTop(stack, 0.6f, 1.6f, -0.5f, 0.5f, 0.0f), 1.0f), true);
  // Nothing over it: the floor.
  CHECK_EQ(Near(data::StandingTop({}, 0.0f, 1.0f, 0.0f, 1.0f, 0.2f), 0.2f), true);
  // Listed arch first, a short moulding low on the shaft last: still the column and its arch, 3.6 m.
  std::vector<data::ColumnTri> shuffled;
  Wall(&shuffled, -4.0f, -0.45f, 0.45f, 3.1f, 3.6f);
  Wall(&shuffled, -4.6f, -0.4f, 0.4f, 0.0f, 3.0f);
  Wall(&shuffled, -4.2f, -0.3f, 0.3f, 0.2f, 0.8f);
  CHECK_EQ(Near(data::StandingTop(shuffled, -5.0f, -3.1f, -0.5f, 0.5f, 0.0f), 3.6f), true);
  // A column beside the footprint in y (inside it in x): not counted.
  std::vector<data::ColumnTri> aside;
  aside.push_back(Tri(1.0f, 0.6f, 0.0f, 1.2f, 0.7f, 0.0f, 1.1f, 0.8f, 3.0f));
  CHECK_EQ(Near(data::StandingTop(aside, 0.6f, 1.6f, -0.5f, 0.5f, 0.0f), 0.0f), true);
  // A triangle just outside the margin: not counted.
  std::vector<data::ColumnTri> beside;
  Wall(&beside, 1.62f, -0.4f, 0.4f, 0.0f, 3.0f);
  CHECK_EQ(Near(data::StandingTop(beside, 0.6f, 1.6f, -0.5f, 0.5f, 0.0f), 0.0f), true);
}

// The box and its place. Breaks caught: a low one boxed, an inside-out footprint, the table's columns read out of
// order or a low line kept, the model's case kept, the turn the wrong way or not at all, the tile's height ignored,
// the box not square to the axes after a turn.
TEST(TileBoxesPlaced) {
  ModelBounds b;
  CHECK_EQ(FootprintBox(-5.0f, -3.1f, -0.5f, 0.5f, 0.0f, 3.6f, &b), true);
  CHECK_EQ(Near(b.lo[0], -5.0f) && Near(b.hi[0], -3.1f) && Near(b.lo[2], 0.0f) && Near(b.hi[2], 3.6f), true);
  CHECK_EQ(FootprintBox(0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.29f, &b), false);
  CHECK_EQ(FootprintBox(1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 2.0f, &b), false);
  std::string model;
  CHECK_EQ(ParseTileBoundsLine("TIC01_J02_01 -5 -3.1 -0.5 0.5 0 3.6", &model, &b), true);
  CHECK_EQ(model == "tic01_j02_01" && Near(b.lo[1], -0.5f) && Near(b.hi[0], -3.1f) && Near(b.hi[2], 3.6f), true);
  CHECK_EQ(ParseTileBoundsLine("# rows 3", &model, &b) || ParseTileBoundsLine("x 0 1 0 1 0", &model, &b), false);
  CHECK_EQ(ParseTileBoundsLine("x 0 1 0 1 0 0.2", &model, &b), false);  // too low to count
  // Turned: a quarter turn anticlockwise takes +x to +y.
  float p[3];
  TilePoint(1.0f, 0.0f, 0.5f, 1, 15.0f, 25.0f, 2.0f, p);
  CHECK_EQ(Near(p[0], 15.0f) && Near(p[1], 26.0f) && Near(p[2], 2.5f), true);
  TilePoint(1.0f, 0.0f, 0.0f, 2, 15.0f, 25.0f, 0.0f, p);
  CHECK_EQ(Near(p[0], 14.0f) && Near(p[1], 25.0f), true);
  TilePoint(1.0f, 0.0f, 0.0f, 3, 15.0f, 25.0f, 0.0f, p);
  CHECK_EQ(Near(p[0], 15.0f) && Near(p[1], 24.0f), true);
  TilePoint(1.0f, 2.0f, 0.0f, 4, 15.0f, 25.0f, 0.0f, p);
  CHECK_EQ(Near(p[0], 16.0f) && Near(p[1], 27.0f), true);
  // A footprint on a tile's east edge, the tile at (5, 15).
  FootprintBox(3.1f, 5.0f, -0.5f, 0.5f, 0.0f, 3.6f, &b);  // a footprint on the tile's east edge
  ObjectBox box = TileBox(b, 2, 5.0f, 15.0f, 0.0f);       // turned twice: on its west edge, x 0..1.9
  CHECK_EQ(Near(box.lo[0], 0.0f) && Near(box.hi[0], 1.9f) && Near(box.lo[1], 14.5f) && Near(box.hi[1], 15.5f), true);
  CHECK_EQ(Near(box.lo[2], 0.0f) && Near(box.hi[2], 3.6f), true);
  box = TileBox(b, 1, 5.0f, 15.0f, 1.5f);                 // a quarter turn: on its north edge, raised 1.5 m
  CHECK_EQ(Near(box.lo[0], 4.5f) && Near(box.hi[0], 5.5f) && Near(box.lo[1], 18.1f) && Near(box.hi[1], 20.0f), true);
  CHECK_EQ(Near(box.lo[2], 1.5f) && Near(box.hi[2], 5.1f), true);
  CHECK_EQ(Near(box.ax, 1.0f) && Near(box.by, 1.0f), true);  // square to the axes
}
