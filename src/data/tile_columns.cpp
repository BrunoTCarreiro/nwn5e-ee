#include "data/tile_columns.h"

#include <algorithm>
#include <cmath>

namespace data {

namespace {

// What stands on the footprint: the triangles StandingTop joins, and its top.
std::vector<const ColumnTri*> Standing(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1,
                                       float floor_z, float* top_out) {
  struct Span {
    float lo, hi;
    const ColumnTri* tri;
  };
  std::vector<Span> spans;
  const float ax0 = x0 + kColumnMargin, ax1 = x1 - kColumnMargin;
  const float ay0 = y0 + kColumnMargin, ay1 = y1 - kColumnMargin;
  for (const ColumnTri& t : tris) {
    const float cx = (t.a[0] + t.b[0] + t.c[0]) / 3.0f, cy = (t.a[1] + t.b[1] + t.c[1]) / 3.0f;
    if (cx < ax0 || cx > ax1 || cy < ay0 || cy > ay1) continue;
    spans.push_back(Span{std::min({t.a[2], t.b[2], t.c[2]}), std::max({t.a[2], t.b[2], t.c[2]}), &t});
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
  float top = floor_z;
  std::vector<const ColumnTri*> out;
  for (const Span& s : spans) {
    if (s.lo > top + kColumnGap) break;  // floating over it: an arch's span, a ceiling
    top = std::max(top, s.hi);
    out.push_back(s.tri);
  }
  *top_out = top;
  return out;
}

// Whether (u, v) is inside the triangle (pu, pv) x 3, its edges included.
bool Inside(float u, float v, const float pu[3], const float pv[3]) {
  const float d = (pv[1] - pv[2]) * (pu[0] - pu[2]) + (pu[2] - pu[1]) * (pv[0] - pv[2]);
  if (d == 0.0f) return false;  // seen edge on: it covers no area
  const float a = ((pv[1] - pv[2]) * (u - pu[2]) + (pu[2] - pu[1]) * (v - pv[2])) / d;
  const float b = ((pv[2] - pv[0]) * (u - pu[2]) + (pu[0] - pu[2]) * (v - pv[2])) / d;
  return a >= 0.0f && b >= 0.0f && a + b <= 1.0f;
}

// Inside the silhouette's own extent, how solid it is: each grid row (and column) from its first covered point to its
// last, the share covered - the rows' mean and the columns' mean, the lower; 0 when nothing's covered.
float Solidity(const std::vector<bool>& covered) {
  float rows = 0, cols = 0;
  int nr = 0, nc = 0;
  for (int pass = 0; pass < 2; ++pass) {
    for (int a = 0; a < kCoverGrid; ++a) {
      int first = -1, last = -1, n = 0;
      for (int b = 0; b < kCoverGrid; ++b) {
        const bool c = pass == 0 ? covered[static_cast<size_t>(b) * kCoverGrid + a] : covered[static_cast<size_t>(a) * kCoverGrid + b];
        if (!c) continue;
        if (first < 0) first = b;
        last = b;
        ++n;
      }
      if (first < 0) continue;
      const float fill = static_cast<float>(n) / (last - first + 1);
      if (pass == 0) { rows += fill; ++nr; } else { cols += fill; ++nc; }
    }
  }
  if (!nr || !nc) return 0.0f;
  return std::min(rows / nr, cols / nc);
}

// The share of the u0..u1 x v0..v1 face's grid points the triangles' (axis `along` dropped) projections cover, and
// (`solid`) the silhouette's solidity.
float Silhouette(const std::vector<const ColumnTri*>& tris, int along, float u0, float u1, float v0, float v1,
                 float* solid) {
  *solid = 0.0f;
  if (!(u1 > u0) || !(v1 > v0)) return 0.0f;
  const int ui = along == 0 ? 1 : 0;  // along x: the face's u is y; along y: it's x
  std::vector<bool> covered(static_cast<size_t>(kCoverGrid) * kCoverGrid, false);
  const float du = (u1 - u0) / kCoverGrid, dv = (v1 - v0) / kCoverGrid;
  for (const ColumnTri* t : tris) {
    const float pu[3] = {t->a[ui], t->b[ui], t->c[ui]}, pv[3] = {t->a[2], t->b[2], t->c[2]};
    const int i0 = std::max(0, static_cast<int>((std::min({pu[0], pu[1], pu[2]}) - u0) / du));
    const int i1 = std::min(kCoverGrid - 1, static_cast<int>((std::max({pu[0], pu[1], pu[2]}) - u0) / du));
    const int j0 = std::max(0, static_cast<int>((std::min({pv[0], pv[1], pv[2]}) - v0) / dv));
    const int j1 = std::min(kCoverGrid - 1, static_cast<int>((std::max({pv[0], pv[1], pv[2]}) - v0) / dv));
    for (int i = i0; i <= i1; ++i) {
      for (int j = j0; j <= j1; ++j) {
        const size_t cell = static_cast<size_t>(i) * kCoverGrid + j;
        if (covered[cell]) continue;
        if (Inside(u0 + (i + 0.5f) * du, v0 + (j + 0.5f) * dv, pu, pv)) covered[cell] = true;
      }
    }
  }
  *solid = Solidity(covered);
  return static_cast<float>(std::count(covered.begin(), covered.end(), true)) / (kCoverGrid * kCoverGrid);
}

}  // namespace

float StandingTop(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z) {
  float top = floor_z;
  Standing(tris, x0, x1, y0, y1, floor_z, &top);
  return top;
}

namespace {

// Where a ray along axis `along` (0: x, 1: y) at (u, v) - the other plan axis, and z - crosses the triangle: its
// coordinate on `along`; false when it doesn't.
bool Crossing(const ColumnTri& t, int along, float u, float v, float* at) {
  const int ui = along == 0 ? 1 : 0;
  const float pu[3] = {t.a[ui], t.b[ui], t.c[ui]}, pv[3] = {t.a[2], t.b[2], t.c[2]};
  const float d = (pv[1] - pv[2]) * (pu[0] - pu[2]) + (pu[2] - pu[1]) * (pv[0] - pv[2]);
  if (d == 0.0f) return false;
  const float a = ((pv[1] - pv[2]) * (u - pu[2]) + (pu[2] - pu[1]) * (v - pv[2])) / d;
  const float b = ((pv[2] - pv[0]) * (u - pu[2]) + (pu[0] - pu[2]) * (v - pv[2])) / d;
  const float c = 1.0f - a - b;
  if (a < 0.0f || b < 0.0f || c < 0.0f) return false;
  *at = a * t.a[along] + b * t.b[along] + c * t.c[along];
  return true;
}

int Cells(float size, float cell, int most) {
  const int n = static_cast<int>(std::lround(size / cell));
  return std::max(1, std::min(most, n));
}

}  // namespace

FitGrid FitGridFor(float x0, float x1, float y0, float y1, float floor_z, float top, const FitParams& params) {
  FitGrid g;
  g.lo[0] = x0;
  g.hi[0] = x1;
  g.lo[1] = y0;
  g.hi[1] = y1;
  g.lo[2] = floor_z;
  g.hi[2] = top;
  g.nx = Cells(x1 - x0, params.plan_cell, kFitMaxCells);
  g.ny = Cells(y1 - y0, params.plan_cell, kFitMaxCells);
  g.nz = Cells(top - floor_z, params.band, kFitMaxBands);
  return g;
}

void CloseHoles(std::vector<bool>* kept, const FitGrid& g) {
  const std::vector<bool> was = *kept;
  auto at = [&](int i, int j, int k) { return (static_cast<size_t>(k) * g.ny + j) * g.nx + i; };
  for (int k = 0; k < g.nz; ++k) {
    for (int j = 0; j < g.ny; ++j) {
      for (int i = 0; i < g.nx; ++i) {
        if (was[at(i, j, k)]) continue;
        const bool x = i > 0 && i + 1 < g.nx && was[at(i - 1, j, k)] && was[at(i + 1, j, k)];
        const bool y = j > 0 && j + 1 < g.ny && was[at(i, j - 1, k)] && was[at(i, j + 1, k)];
        const bool z = k > 0 && k + 1 < g.nz && was[at(i, j, k - 1)] && was[at(i, j, k + 1)];
        if (x || y || z) (*kept)[at(i, j, k)] = true;
      }
    }
  }
}

std::vector<float> CellFills(const std::vector<const ColumnTri*>& tris, const FitGrid& g) {
  const int n[3] = {g.nx, g.ny, g.nz};
  float size[3];
  for (int k = 0; k < 3; ++k) size[k] = (g.hi[k] - g.lo[k]) / n[k];
  std::vector<int> blocked[2];
  for (int along = 0; along < 2; ++along) {
    const int across = along == 0 ? 1 : 0;
    blocked[along].assign(static_cast<size_t>(g.nx) * g.ny * g.nz, 0);
    // The rays along this axis: kFitRays a cell across, kFitRays a band up.
    const int ru = n[across] * kFitRays, rv = g.nz * kFitRays;
    for (int iu = 0; iu < ru; ++iu) {
      const float u = g.lo[across] + (iu + 0.5f) * size[across] / kFitRays;
      for (int iv = 0; iv < rv; ++iv) {
        const float v = g.lo[2] + (iv + 0.5f) * size[2] / kFitRays;
        std::vector<float> hits;
        for (const ColumnTri* t : tris) {
          float at = 0.0f;
          if (Crossing(*t, along, u, v, &at)) hits.push_back(at);
        }
        if (hits.empty()) continue;
        std::sort(hits.begin(), hits.end());
        const bool closed = hits.size() % 2 == 0;
        const int cu = iu / kFitRays, cv = iv / kFitRays;
        for (int c = 0; c < n[along]; ++c) {
          const float a0 = g.lo[along] + c * size[along], a1 = a0 + size[along];
          bool in = false;
          for (size_t h = 0; h < hits.size() && !in; ++h) in = hits[h] >= a0 && hits[h] <= a1;
          for (size_t h = 0; closed && h + 1 < hits.size() && !in; h += 2) in = hits[h] < a1 && hits[h + 1] > a0;
          if (!in) continue;
          const int i = along == 0 ? c : cu, j = along == 0 ? cu : c;
          ++blocked[along][(static_cast<size_t>(cv) * g.ny + j) * g.nx + i];
        }
      }
    }
  }
  std::vector<float> fills(blocked[0].size());
  for (size_t i = 0; i < fills.size(); ++i) {
    fills[i] = static_cast<float>(std::max(blocked[0][i], blocked[1][i])) / (kFitRays * kFitRays);
  }
  return fills;
}

std::vector<FitBox> MergeCells(const std::vector<bool>& kept, const FitGrid& g) {
  std::vector<bool> taken(kept.size(), false);
  auto at = [&](int i, int j, int k) { return (static_cast<size_t>(k) * g.ny + j) * g.nx + i; };
  auto free = [&](int i, int j, int k) { return kept[at(i, j, k)] && !taken[at(i, j, k)]; };
  float size[3];
  const int n[3] = {g.nx, g.ny, g.nz};
  for (int k = 0; k < 3; ++k) size[k] = (g.hi[k] - g.lo[k]) / n[k];
  std::vector<FitBox> out;
  for (int k = 0; k < g.nz; ++k) {
    for (int j = 0; j < g.ny; ++j) {
      for (int i = 0; i < g.nx; ++i) {
        if (!free(i, j, k)) continue;
        int i1 = i;
        while (i1 + 1 < g.nx && free(i1 + 1, j, k)) ++i1;
        int j1 = j;
        for (bool row = true; row && j1 + 1 < g.ny;) {
          for (int a = i; a <= i1 && row; ++a) row = free(a, j1 + 1, k);
          if (row) ++j1;
        }
        int k1 = k;
        for (bool slab = true; slab && k1 + 1 < g.nz;) {
          for (int b = j; b <= j1 && slab; ++b) {
            for (int a = i; a <= i1 && slab; ++a) slab = free(a, b, k1 + 1);
          }
          if (slab) ++k1;
        }
        for (int c = k; c <= k1; ++c) {
          for (int b = j; b <= j1; ++b) {
            for (int a = i; a <= i1; ++a) taken[at(a, b, c)] = true;
          }
        }
        FitBox box;
        box.lo[0] = g.lo[0] + i * size[0];
        box.hi[0] = g.lo[0] + (i1 + 1) * size[0];
        box.lo[1] = g.lo[1] + j * size[1];
        box.hi[1] = g.lo[1] + (j1 + 1) * size[1];
        box.lo[2] = g.lo[2] + k * size[2];
        box.hi[2] = g.lo[2] + (k1 + 1) * size[2];
        out.push_back(box);
      }
    }
  }
  return out;
}

std::vector<FitBox> FitFootprint(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1,
                                 float floor_z, const FitParams& params, float* top, std::vector<float>* fills) {
  float standing_top = floor_z;
  const std::vector<const ColumnTri*> standing = Standing(tris, x0, x1, y0, y1, floor_z, &standing_top);
  if (top) *top = standing_top;
  if (fills) fills->clear();
  if (standing.empty() || !(standing_top > floor_z)) return {};
  const FitGrid grid = FitGridFor(x0, x1, y0, y1, floor_z, standing_top, params);
  const std::vector<float> cell = CellFills(standing, grid);
  if (fills) *fills = cell;
  std::vector<bool> kept(cell.size());
  for (size_t i = 0; i < cell.size(); ++i) kept[i] = cell[i] >= params.fill;
  CloseHoles(&kept, grid);
  const size_t count = static_cast<size_t>(std::count(kept.begin(), kept.end(), true));
  if (count && count >= params.whole * kept.size()) {  // solid all along: the box as it was
    FitBox whole;
    for (int k = 0; k < 3; ++k) {
      whole.lo[k] = grid.lo[k];
      whole.hi[k] = grid.hi[k];
    }
    return {whole};
  }
  return MergeCells(kept, grid);
}

void SideCoverage(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z, float top,
                  float out[4]) {
  float joined_top = floor_z;
  const std::vector<const ColumnTri*> standing = Standing(tris, x0, x1, y0, y1, floor_z, &joined_top);
  out[0] = Silhouette(standing, 0, y0, y1, floor_z, top, &out[2]);
  out[1] = Silhouette(standing, 1, x0, x1, floor_z, top, &out[3]);
}

}  // namespace data
