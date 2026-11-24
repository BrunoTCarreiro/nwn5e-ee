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
// One open sheet between two points in plan: a vertical quad from (x0, y0) to (x1, y1), z0..z1.
void Panel(std::vector<ColumnTri>* out, float x0, float y0, float x1, float y1, float z0, float z1) {
  const float a[3] = {x0, y0, z0}, b[3] = {x1, y1, z0}, c[3] = {x1, y1, z1}, d[3] = {x0, y0, z1};
  out->push_back(Tri(a, b, c));
  out->push_back(Tri(a, c, d));
}
// A closed prism over four corners in plan (x y each, in order round), z0..z1: its sides and its ends.
void Prism(std::vector<ColumnTri>* out, const float c[8], float z0, float z1) {
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) % 4;
    const float a[3] = {c[2 * i], c[2 * i + 1], z0}, b[3] = {c[2 * j], c[2 * j + 1], z0};
    const float d[3] = {c[2 * j], c[2 * j + 1], z1}, e[3] = {c[2 * i], c[2 * i + 1], z1};
    out->push_back(Tri(a, b, d));
    out->push_back(Tri(a, d, e));
  }
  for (const float z : {z0, z1}) {
    const float p0[3] = {c[0], c[1], z}, p1[3] = {c[2], c[3], z}, p2[3] = {c[4], c[5], z}, p3[3] = {c[6], c[7], z};
    out->push_back(Tri(p0, p1, p2));
    out->push_back(Tri(p0, p2, p3));
  }
}
std::vector<ColumnTri> SeeThrough(std::vector<ColumnTri> tris) {
  for (ColumnTri& t : tris) t.see_through = true;
  return tris;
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
  // Bars only: all gaps to the cells; a bar the rays meet boxed at its own 4 cm (the tight fallback), never a box
  // across the gaps between them.
  auto barred = [](const std::vector<FitBox>& fit, float under) {
    for (const FitBox& b : fit) {
      if (b.lo[2] < under && (b.hi[0] - b.lo[0] > 0.05f || b.hi[1] - b.lo[1] > 0.05f)) return false;
    }
    return true;
  };
  fit = FitFootprint(cage, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f);
  CHECK_EQ(barred(fit, 2.0f), true);
  Solid(&cage, 0.1f, 1.9f, 0.1f, 1.9f, 2.0f, 3.0f);  // its solid roof, a band thick
  fit = FitFootprint(cage, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f);
  bool roof = false;
  for (const FitBox& b : fit) roof = roof || (b.lo[2] >= 1.9f && b.hi[0] - b.lo[0] > 1.0f);
  CHECK_EQ(roof && barred(fit, 1.9f), true);  // the roof kept, only the bars under it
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

// The tight fallback (fix, 2026-11-24: the cells dropped tree trunks, cacti and posts narrower than a cell or
// straddling cells). Breaks caught: a trunk on the corner of four cells dropped, or boxed at the cells' width and not
// its own, or cut into a box a band; a sapling straddling two cells dropped; a two-sided one (each face twice) lost; a
// see-through one boxed; a slat thinner than kSolidDepth boxed; an open sheet, two crossed, or a corner of two (one
// piece, two planes; two-sided, its back faces taken for planes of their own) boxed; a half-round trunk (three sides,
// open behind) lost; a stub's box from and to its band's slices and not its own bottom and top; a trunk's box past the
// footprint's edge; two stems a crack apart two boxes; a doorway's two jambs one box across the opening; a solid the
// kept cells already have boxed again; a post no ray meets boxed, or one a ray meets dropped; an arch's span wider than
// kSolidMost boxed, or its legs lost with it; a post boxed as wide as the crossbar it carries.
TEST(TileFitTightFallback) {
  auto one = [](const std::vector<FitBox>& fit, float x0, float x1, float y0, float y1, float z0, float z1) {
    return fit.size() == 1 && Near(fit[0].lo[0], x0) && Near(fit[0].hi[0], x1) && Near(fit[0].lo[1], y0) &&
           Near(fit[0].hi[1], y1) && Near(fit[0].lo[2], z0) && Near(fit[0].hi[2], z1);
  };
  // A trunk 0.3 m across, 2.5 m tall, on the corner of four cells - a quarter of each: under kFitFill.
  std::vector<ColumnTri> trunk;
  Solid(&trunk, 0.35f, 0.65f, 0.35f, 0.65f, 0.0f, 2.5f);
  CHECK_EQ(one(FitFootprint(trunk, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.35f, 0.65f, 0.35f, 0.65f, 0.0f, 2.5f), true);
  std::vector<ColumnTri> two_sided;  // each face, then its back
  for (const ColumnTri& t : trunk) {
    two_sided.push_back(t);
    two_sided.push_back(Tri(t.a, t.c, t.b));
  }
  CHECK_EQ(one(FitFootprint(two_sided, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.35f, 0.65f, 0.35f, 0.65f, 0.0f, 2.5f), true);
  CHECK_EQ(FitFootprint(SeeThrough(trunk), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  // A sapling 6 cm across straddling two cells: its own 6 cm.
  std::vector<ColumnTri> sapling;
  Solid(&sapling, 0.47f, 0.53f, 0.16f, 0.22f, 0.0f, 2.0f);
  CHECK_EQ(one(FitFootprint(sapling, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.47f, 0.53f, 0.16f, 0.22f, 0.0f, 2.0f), true);
  std::vector<FitBox> fit;
  // A slat 1 cm thick: under kSolidDepth, a sheet.
  std::vector<ColumnTri> slat;
  Solid(&slat, 0.35f, 0.65f, 0.495f, 0.505f, 0.0f, 2.0f);
  CHECK_EQ(FitFootprint(slat, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  // A leaf's sheet 0.3 m wide, two crossed, and a corner of two: one plane each, or two.
  std::vector<ColumnTri> sheet;
  Sheet(&sheet, 0.6f, 0.35f, 0.65f, 0.0f, 2.5f);
  CHECK_EQ(FitFootprint(sheet, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  std::vector<ColumnTri> crossed;
  Panel(&crossed, 0.35f, 0.35f, 0.65f, 0.65f, 0.0f, 2.5f);
  Panel(&crossed, 0.35f, 0.65f, 0.65f, 0.35f, 0.0f, 2.5f);
  CHECK_EQ(FitFootprint(crossed, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  std::vector<ColumnTri> corner;
  Panel(&corner, 0.35f, 0.35f, 0.65f, 0.35f, 0.0f, 2.5f);
  Panel(&corner, 0.65f, 0.35f, 0.65f, 0.65f, 0.0f, 2.5f);
  CHECK_EQ(FitFootprint(corner, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  std::vector<ColumnTri> corner_two_sided;  // its back faces in its own two planes
  for (const ColumnTri& t : corner) {
    corner_two_sided.push_back(t);
    corner_two_sided.push_back(Tri(t.a, t.c, t.b));
  }
  CHECK_EQ(FitFootprint(corner_two_sided, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  // A trunk drawn as its front half - three sides, open behind: three planes, 0.2 m deep.
  std::vector<ColumnTri> half;
  Panel(&half, 0.4f, 0.4f, 0.6f, 0.4f, 0.0f, 2.0f);
  Panel(&half, 0.6f, 0.4f, 0.6f, 0.6f, 0.0f, 2.0f);
  Panel(&half, 0.6f, 0.6f, 0.4f, 0.6f, 0.0f, 2.0f);
  CHECK_EQ(one(FitFootprint(half, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.4f, 0.6f, 0.4f, 0.6f, 0.0f, 2.0f), true);
  // A stub from 0.24 m to 0.8 m, a cell off the trunk: its box from its own bottom to its own top, not its slices'.
  std::vector<ColumnTri> stub = trunk;
  Solid(&stub, 1.3f, 1.4f, 0.05f, 0.15f, 0.24f, 0.8f);
  bool stub_own = false;
  for (const FitBox& b : FitFootprint(stub, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f)) {
    stub_own = stub_own || (b.lo[0] > 1.2f && Near(b.lo[2], 0.24f) && Near(b.hi[2], 0.8f));
  }
  CHECK_EQ(stub_own, true);
  // A trunk over the footprint's edge: its box ends at the edge.
  std::vector<ColumnTri> edge;
  Solid(&edge, 0.8f, 1.2f, 0.35f, 0.65f, 0.0f, 2.0f);
  fit = FitFootprint(edge, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
  bool inside = !fit.empty();
  for (const FitBox& b : fit) inside = inside && b.hi[0] <= 1.001f;
  CHECK_EQ(inside, true);
  // Two stems 1 cm apart on one foot (kSolidTouch): one box, not two.
  std::vector<ColumnTri> stems;
  Solid(&stems, 0.17f, 0.24f, 0.45f, 0.55f, 0.0f, 0.2f);
  Solid(&stems, 0.17f, 0.2f, 0.45f, 0.55f, 0.2f, 2.0f);
  Solid(&stems, 0.21f, 0.24f, 0.45f, 0.55f, 0.2f, 2.0f);
  CHECK_EQ(one(FitFootprint(stems, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.17f, 0.24f, 0.45f, 0.55f, 0.0f, 2.0f), true);
  // A doorway's two jambs, 10 cm wide, 0.6 m apart: a box each, none across the opening.
  std::vector<ColumnTri> doorway;
  Solid(&doorway, 0.1f, 0.2f, 0.4f, 0.55f, 0.0f, 2.2f);
  Solid(&doorway, 0.8f, 0.9f, 0.4f, 0.55f, 0.0f, 2.2f);
  fit = FitFootprint(doorway, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
  bool across = false;
  for (const FitBox& b : fit) across = across || b.hi[0] - b.lo[0] > 0.15f;
  CHECK_EQ(fit.size() == 2 && !across, true);
  // A block filling one cell: the cells' box only.
  std::vector<ColumnTri> block;
  Solid(&block, 0.02f, 0.48f, 0.02f, 0.48f, 0.0f, 2.0f);
  CHECK_EQ(FitFootprint(block, -0.5f, 1.0f, -0.5f, 1.0f, 0.0f).size(), static_cast<size_t>(1));
  // Real fill (kSolidFill): a post 3 cm across between the rays (every 12.5 cm) has none; on one, it's boxed.
  std::vector<ColumnTri> missed, met;
  Solid(&missed, 0.235f, 0.265f, 0.235f, 0.265f, 0.0f, 2.0f);
  Solid(&met, 0.17f, 0.2f, 0.17f, 0.2f, 0.0f, 2.0f);
  CHECK_EQ(FitFootprint(missed, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f).empty(), true);
  CHECK_EQ(one(FitFootprint(met, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.17f, 0.2f, 0.17f, 0.2f, 0.0f, 2.0f), true);
  // An arch, one piece: legs 10 cm, a span 0.8 m wide on them (wider than kSolidMost: the cells' to fit).
  std::vector<ColumnTri> arch;
  Solid(&arch, 0.1f, 0.2f, 0.45f, 0.55f, 0.0f, 2.0f);
  Solid(&arch, 0.8f, 0.9f, 0.45f, 0.55f, 0.0f, 2.0f);
  Solid(&arch, 0.1f, 0.9f, 0.45f, 0.55f, 2.0f, 2.2f);
  fit = FitFootprint(arch, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
  bool wide = false, legs = true;
  for (const FitBox& b : fit) {
    wide = wide || b.hi[0] - b.lo[0] > 0.15f;
    legs = legs && Near(b.lo[2], 0.0f) && b.hi[2] > 1.8f;
  }
  CHECK_EQ(fit.size() == 2 && !wide && legs, true);
  // A post 10 cm across carrying a crossbar 0.5 m long at 1.3 m, one piece: the post's box under it stays 10 cm.
  std::vector<ColumnTri> post;
  Solid(&post, 0.1f, 0.2f, 0.45f, 0.55f, 0.0f, 1.3f);
  Solid(&post, 0.1f, 0.2f, 0.45f, 0.55f, 1.3f, 2.0f);
  Solid(&post, 0.2f, 0.7f, 0.45f, 0.55f, 1.3f, 1.45f);
  fit = FitFootprint(post, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
  bool foot = false, bar = false;
  for (const FitBox& b : fit) {
    foot = foot || (Near(b.lo[2], 0.0f) && b.hi[0] - b.lo[0] < 0.15f);
    bar = bar || b.hi[0] > 0.65f;
  }
  CHECK_EQ(foot && bar, true);
}

// The footprint's own shape (fix, 2026-11-24: tic01_o06_01's diamond-shaped pit took in the stone block in its
// rectangle's corner). Breaks caught: a block in the rectangle's corner, off the diamond, counted; the slack lost (a
// rim just outside its edge dropped); the shape's middle missed; a footprint without a shape not its whole rectangle.
TEST(TileFitShapePick) {
  Footprint diamond;
  diamond.x0 = -1.0f;
  diamond.x1 = 1.0f;
  diamond.y0 = -1.0f;
  diamond.y1 = 1.0f;
  diamond.shape = {0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f};
  std::vector<ColumnTri> corner;  // in the rectangle's north-west corner, 0.28 m and more off the diamond
  Solid(&corner, -0.95f, -0.7f, 0.7f, 0.95f, 0.0f, 3.0f);
  CHECK_EQ(Near(StandingTop(corner, diamond), 0.0f), true);
  CHECK_EQ(Near(StandingTop(corner, -1.0f, 1.0f, -1.0f, 1.0f, 0.0f), 3.0f), true);
  std::vector<ColumnTri> rim;  // a planter's rim 10 cm outside the diamond's north-west edge
  Panel(&rim, -0.9f, 0.2414f, -0.3f, 0.8414f, 0.0f, 0.5f);
  CHECK_EQ(Near(StandingTop(rim, diamond), 0.5f), true);
  std::vector<ColumnTri> column;
  Solid(&column, -0.2f, 0.2f, -0.2f, 0.2f, 0.0f, 2.0f);
  CHECK_EQ(Near(StandingTop(column, diamond), 2.0f), true);
}

// What hangs into a pit (fix, 2026-11-24: the pit's chain, from 1.4 m down in it to its ceiling fitting at 7 m, made
// a 7 m box). Breaks caught: a see-through chain from the pit standing on it; a solid piling from the water under a
// dock left out; a see-through thing on the floor left out; the depth's edge off.
TEST(TileFitHangingChain) {
  std::vector<ColumnTri> chain;
  Panel(&chain, 0.4f, 0.5f, 0.6f, 0.5f, -1.4f, 7.0f);
  CHECK_EQ(Near(StandingTop(SeeThrough(chain), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.0f), true);
  CHECK_EQ(Near(StandingTop(chain, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 7.0f), true);  // solid: a post from the pit
  std::vector<ColumnTri> piling;
  Solid(&piling, 0.4f, 0.6f, 0.4f, 0.6f, -2.0f, 1.0f);
  CHECK_EQ(Near(StandingTop(piling, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 1.0f), true);
  std::vector<ColumnTri> net;  // see-through, on the floor
  Panel(&net, 0.2f, 0.5f, 0.8f, 0.5f, 0.0f, 2.0f);
  CHECK_EQ(Near(StandingTop(SeeThrough(net), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 2.0f), true);
  std::vector<ColumnTri> shallow, deep;  // the depth's edge: 0.7 m down stands, 0.8 m hangs
  Panel(&shallow, 0.4f, 0.5f, 0.6f, 0.5f, -0.7f, 2.0f);
  Panel(&deep, 0.4f, 0.5f, 0.6f, 0.5f, -0.8f, 2.0f);
  CHECK_EQ(Near(StandingTop(SeeThrough(shallow), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 2.0f), true);
  CHECK_EQ(Near(StandingTop(SeeThrough(deep), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f), 0.0f), true);
}
