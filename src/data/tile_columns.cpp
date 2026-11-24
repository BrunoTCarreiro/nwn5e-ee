#include "data/tile_columns.h"

#include <algorithm>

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

void SideCoverage(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z, float top,
                  float out[2]) {
  float joined_top = floor_z;
  const std::vector<const ColumnTri*> standing = Standing(tris, x0, x1, y0, y1, floor_z, &joined_top);
  out[0] = Silhouette(standing, 0, y0, y1, floor_z, top, &out[2]);
  out[1] = Silhouette(standing, 1, x0, x1, floor_z, top, &out[3]);
}

}  // namespace data
