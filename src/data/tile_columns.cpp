#include "data/tile_columns.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace data {

namespace {

// A corner's key: its position to the centimetre (offset so it packs into 21 bits a coordinate).
long long CornerKey(const float p[3]) {
  long long key = 0;
  for (int k = 0; k < 3; ++k) {
    const long long v = static_cast<long long>(std::lround(p[k] * 100.0f)) + (1LL << 20);
    key = (key << 21) | (v & ((1LL << 21) - 1));
  }
  return key;
}

// Whether (x, y) is over the footprint: at least kColumnMargin in from its rectangle's edge, and within kShapeSlack of
// one of its own faces.
bool Over(const Footprint& at, float x, float y) {
  const float m = kColumnMargin;
  if (x < at.x0 + m || x > at.x1 - m || y < at.y0 + m || y > at.y1 - m) return false;
  if (at.shape.size() < 6) return true;
  for (size_t t = 0; t + 5 < at.shape.size(); t += 6) {
    const float* s = &at.shape[t];
    const float d = (s[3] - s[5]) * (s[0] - s[4]) + (s[4] - s[2]) * (s[1] - s[5]);
    if (d != 0.0f) {
      const float a = ((s[3] - s[5]) * (x - s[4]) + (s[4] - s[2]) * (y - s[5])) / d;
      const float b = ((s[5] - s[1]) * (x - s[4]) + (s[0] - s[4]) * (y - s[5])) / d;
      if (a >= 0.0f && b >= 0.0f && a + b <= 1.0f) return true;
    }
    for (int e = 0; e < 3; ++e) {
      const float* p = &s[2 * e];
      const float* q = &s[2 * ((e + 1) % 3)];
      const float dx = q[0] - p[0], dy = q[1] - p[1], len = dx * dx + dy * dy;
      const float u = len > 0.0f ? std::max(0.0f, std::min(1.0f, ((x - p[0]) * dx + (y - p[1]) * dy) / len)) : 0.0f;
      const float ex = p[0] + u * dx - x, ey = p[1] + u * dy - y;
      if (ex * ex + ey * ey <= kShapeSlack * kShapeSlack) return true;
    }
  }
  return false;
}

// The triangles' pieces: joined where they share a corner. Each triangle's piece's index.
std::vector<int> Pieces(const std::vector<const ColumnTri*>& tris, int* count) {
  std::vector<int> parent(tris.size());
  for (size_t i = 0; i < parent.size(); ++i) parent[i] = static_cast<int>(i);
  auto find = [&](int i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
  };
  std::unordered_map<long long, int> first;
  for (size_t i = 0; i < tris.size(); ++i) {
    for (const float* p : {tris[i]->a, tris[i]->b, tris[i]->c}) {
      const auto it = first.emplace(CornerKey(p), static_cast<int>(i));
      if (!it.second) parent[find(static_cast<int>(i))] = find(it.first->second);
    }
  }
  std::vector<int> out(tris.size());
  std::unordered_map<int, int> index;
  for (size_t i = 0; i < tris.size(); ++i) {
    const auto it = index.emplace(find(static_cast<int>(i)), static_cast<int>(index.size()));
    out[i] = it.first->second;
  }
  *count = static_cast<int>(index.size());
  return out;
}

float Low(const ColumnTri& t) { return std::min({t.a[2], t.b[2], t.c[2]}); }
float High(const ColumnTri& t) { return std::max({t.a[2], t.b[2], t.c[2]}); }

// What stands on the footprint: the triangles StandingTop joins, and its top; `sunk`: the pieces left out, hanging
// into a pit.
std::vector<const ColumnTri*> Standing(const std::vector<ColumnTri>& tris, const Footprint& at, float* top_out,
                                       int* sunk = nullptr) {
  std::vector<const ColumnTri*> on;
  for (const ColumnTri& t : tris) {
    if (Over(at, (t.a[0] + t.b[0] + t.c[0]) / 3.0f, (t.a[1] + t.b[1] + t.c[1]) / 3.0f)) on.push_back(&t);
  }
  int pieces = 0;
  const std::vector<int> piece = Pieces(on, &pieces);
  struct Of {
    float low = 0.0f;
    int tris = 0, clear = 0;
  };
  std::vector<Of> of(static_cast<size_t>(pieces));
  for (size_t i = 0; i < on.size(); ++i) {
    Of& p = of[static_cast<size_t>(piece[i])];
    p.low = p.tris ? std::min(p.low, Low(*on[i])) : Low(*on[i]);
    ++p.tris;
    if (on[i]->see_through) ++p.clear;
  }
  // A see-through piece reaching more than kColumnSunk under the floor: hanging into a pit.
  auto hangs = [&](const Of& p) { return p.low < at.floor_z - kColumnSunk && 2 * p.clear > p.tris; };
  if (sunk) *sunk = static_cast<int>(std::count_if(of.begin(), of.end(), hangs));
  struct Span {
    float lo, hi;
    const ColumnTri* tri;
  };
  std::vector<Span> spans;
  for (size_t i = 0; i < on.size(); ++i) {
    if (hangs(of[static_cast<size_t>(piece[i])])) continue;
    spans.push_back(Span{Low(*on[i]), High(*on[i]), on[i]});
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
  float top = at.floor_z;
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

float StandingTop(const std::vector<ColumnTri>& tris, const Footprint& at) {
  float top = at.floor_z;
  Standing(tris, at, &top);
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

namespace {

float Area(const FitBox& b) { return (b.hi[0] - b.lo[0]) * (b.hi[1] - b.lo[1]); }

bool Overlap(const float alo[2], const float ahi[2], const float blo[2], const float bhi[2], float slack = 0.0f) {
  return alo[0] <= bhi[0] + slack && blo[0] <= ahi[0] + slack && alo[1] <= bhi[1] + slack && blo[1] <= ahi[1] + slack;
}

// Whether a piece is solid (tile_columns.h, the evidence): its faces in three planes or more (a sheet's lie in one, a
// fold's or a corner's or two crossed sheets' in two; a two-sided one's back faces in its own), and its depth - the
// least of its extents along its own faces' normals: a trunk's or a post's thickness - kSolidDepth or more.
bool SolidPiece(const std::vector<const ColumnTri*>& piece, float least_depth) {
  struct Plane {
    float n[3], d;
  };
  std::vector<Plane> planes;
  float depth = std::numeric_limits<float>::max();
  const size_t step = std::max<size_t>(1, piece.size() / 64);  // at most 64 of its faces' normals tried for the depth
  for (size_t i = 0; i < piece.size(); ++i) {
    const ColumnTri& t = *piece[i];
    const float u[3] = {t.b[0] - t.a[0], t.b[1] - t.a[1], t.b[2] - t.a[2]};
    const float v[3] = {t.c[0] - t.a[0], t.c[1] - t.a[1], t.c[2] - t.a[2]};
    float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(len > 1e-8f)) continue;  // a sliver: no normal
    for (float& c : n) c /= len;
    const float d = n[0] * t.a[0] + n[1] * t.a[1] + n[2] * t.a[2];
    bool known = false;
    for (const Plane& q : planes) {
      const float c = n[0] * q.n[0] + n[1] * q.n[1] + n[2] * q.n[2];  // (a back face: the same plane, turned)
      if (std::fabs(c) >= kPlaneCos && std::fabs(d - (c < 0.0f ? -q.d : q.d)) <= kPlaneGap) known = true;
    }
    if (!known && planes.size() < 3) planes.push_back(Plane{{n[0], n[1], n[2]}, d});
    if (i % step) continue;
    float lo = std::numeric_limits<float>::max(), hi = -lo;
    for (const ColumnTri* s : piece) {
      for (const float* p : {s->a, s->b, s->c}) {
        const float e = p[0] * n[0] + p[1] * n[1] + p[2] * n[2];
        lo = std::min(lo, e);
        hi = std::max(hi, e);
      }
    }
    depth = std::min(depth, hi - lo);
  }
  return planes.size() >= 3 && depth >= least_depth;
}

struct Section {
  float lo[2], hi[2];
};

// What the piece's triangles cut at height h: a segment each triangle crossing it, the segments within kSolidTouch of
// each other one section - a trunk's ring, a post's, each stem of a cactus, each branch - its extent.
std::vector<Section> Sections(const std::vector<const ColumnTri*>& piece, float h) {
  std::vector<Section> seg;
  for (const ColumnTri* t : piece) {
    const float* p[3] = {t->a, t->b, t->c};
    float at[2][2];
    int n = 0;
    for (int e = 0; e < 3 && n < 2; ++e) {
      const float* a = p[e];
      const float* b = p[(e + 1) % 3];
      if ((a[2] > h) == (b[2] > h)) continue;
      const float u = (h - a[2]) / (b[2] - a[2]);
      at[n][0] = a[0] + u * (b[0] - a[0]);
      at[n][1] = a[1] + u * (b[1] - a[1]);
      ++n;
    }
    if (n < 2) continue;
    Section s;
    for (int k = 0; k < 2; ++k) {
      s.lo[k] = std::min(at[0][k], at[1][k]);
      s.hi[k] = std::max(at[0][k], at[1][k]);
    }
    seg.push_back(s);
  }
  std::vector<int> parent(seg.size());
  for (size_t i = 0; i < seg.size(); ++i) parent[i] = static_cast<int>(i);
  auto find = [&](int i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
  };
  for (size_t i = 0; i < seg.size(); ++i) {
    for (size_t j = i + 1; j < seg.size(); ++j) {
      if (!Overlap(seg[i].lo, seg[i].hi, seg[j].lo, seg[j].hi, kSolidTouch)) continue;
      parent[find(static_cast<int>(i))] = find(static_cast<int>(j));
    }
  }
  std::vector<Section> out;
  std::vector<int> index(seg.size(), -1);
  for (size_t i = 0; i < seg.size(); ++i) {
    const int r = find(static_cast<int>(i));
    if (index[static_cast<size_t>(r)] < 0) {
      index[static_cast<size_t>(r)] = static_cast<int>(out.size());
      out.push_back(seg[i]);
      continue;
    }
    Section& s = out[static_cast<size_t>(index[static_cast<size_t>(r)])];
    for (int k = 0; k < 2; ++k) {
      s.lo[k] = std::min(s.lo[k], seg[i].lo[k]);
      s.hi[k] = std::max(s.hi[k], seg[i].hi[k]);
    }
  }
  return out;
}

// The narrow solids the kept cells leave out (tile_columns.h, the tight fallback): each solid piece's sections, band by
// band, a box at their own extent where the cells under it have real fill and the kept ones don't already cover it.
std::vector<FitBox> SolidBoxes(const std::vector<const ColumnTri*>& standing, const FitGrid& g,
                               const std::vector<bool>& kept, const std::vector<float>& fills, const FitParams& params,
                               FitCount* count) {
  std::vector<const ColumnTri*> opaque;  // the see-through set aside: never solid
  for (const ColumnTri* t : standing) {
    if (!t->see_through) opaque.push_back(t);
  }
  int pieces = 0;
  const std::vector<int> piece = Pieces(opaque, &pieces);
  std::vector<std::vector<const ColumnTri*>> by(static_cast<size_t>(pieces));
  for (size_t i = 0; i < opaque.size(); ++i) by[static_cast<size_t>(piece[i])].push_back(opaque[i]);
  const float size[3] = {(g.hi[0] - g.lo[0]) / g.nx, (g.hi[1] - g.lo[1]) / g.ny, (g.hi[2] - g.lo[2]) / g.nz};
  const float step = size[2] / kFitRays;
  std::vector<FitBox> out;
  for (const std::vector<const ColumnTri*>& p : by) {
    if (!SolidPiece(p, params.solid_depth)) continue;  // a sheet: a leaf, a card, a plank's face, a fold
    float low = std::numeric_limits<float>::max(), high = -low;
    for (const ColumnTri* t : p) {
      low = std::min(low, Low(*t));
      high = std::max(high, High(*t));
    }
    std::vector<size_t> under;  // the piece's boxes in the band below
    for (int k = 0; k < g.nz; ++k) {
      const float z0 = g.lo[2] + k * size[2];
      std::vector<FitBox> band;  // its sections at kFitRays heights, joined where they overlap
      for (int r = 0; r < kFitRays; ++r) {
        const float h = z0 + (r + 0.5f) * step;
        for (const Section& s : Sections(p, h)) {
          if (s.hi[0] - s.lo[0] > params.solid_most || s.hi[1] - s.lo[1] > params.solid_most) continue;  // the cells'
          FitBox b;
          for (int a = 0; a < 2; ++a) {
            b.lo[a] = s.lo[a];
            b.hi[a] = s.hi[a];
          }
          b.lo[2] = std::max(low, h - step / 2.0f);
          b.hi[2] = std::min(high, h + step / 2.0f);
          bool joined = false;
          for (FitBox& o : band) {
            if (!Overlap(o.lo, o.hi, b.lo, b.hi)) continue;
            for (int a = 0; a < 3; ++a) {
              o.lo[a] = std::min(o.lo[a], b.lo[a]);
              o.hi[a] = std::max(o.hi[a], b.hi[a]);
            }
            joined = true;
            break;
          }
          if (!joined) band.push_back(b);
        }
      }
      std::vector<size_t> here;
      for (FitBox b : band) {
        for (int a = 0; a < 2; ++a) {
          b.lo[a] = std::max(b.lo[a], g.lo[a]);
          b.hi[a] = std::min(b.hi[a], g.hi[a]);
        }
        if (!(b.hi[0] > b.lo[0]) || !(b.hi[1] > b.lo[1]) || !(b.hi[2] > b.lo[2])) continue;
        float covered = 0.0f, most = 0.0f;
        for (int j = 0; j < g.ny; ++j) {
          for (int i = 0; i < g.nx; ++i) {
            const float ox = std::min(b.hi[0], g.lo[0] + (i + 1) * size[0]) - std::max(b.lo[0], g.lo[0] + i * size[0]);
            const float oy = std::min(b.hi[1], g.lo[1] + (j + 1) * size[1]) - std::max(b.lo[1], g.lo[1] + j * size[1]);
            if (!(ox > 0.0f) || !(oy > 0.0f)) continue;
            const size_t at = (static_cast<size_t>(k) * g.ny + j) * g.nx + i;
            most = std::max(most, fills[at]);
            if (kept[at]) covered += ox * oy;
          }
        }
        if (covered >= kSolidCovered * Area(b)) continue;  // the cells have it
        if (most < params.solid_fill) continue;            // no real fill: the rays saw next to nothing there
        if (count) ++count->solid;
        bool merged = false;  // on the piece's box in the band under it: one box, unless it leans, spreads or narrows
        for (size_t o : under) {
          if (merged || !Overlap(out[o].lo, out[o].hi, b.lo, b.hi)) continue;
          FitBox u;
          for (int a = 0; a < 3; ++a) {
            u.lo[a] = std::min(out[o].lo[a], b.lo[a]);
            u.hi[a] = std::max(out[o].hi[a], b.hi[a]);
          }
          if (Area(u) > kSolidStack * std::min(Area(out[o]), Area(b))) continue;
          out[o] = u;
          here.push_back(o);
          merged = true;
        }
        if (!merged) {
          here.push_back(out.size());
          out.push_back(b);
        }
      }
      under = here;
    }
  }
  if (count) count->solid_boxes = static_cast<int>(out.size());
  return out;
}

}  // namespace

std::vector<FitBox> FitFootprint(const std::vector<ColumnTri>& tris, const Footprint& at, const FitParams& params,
                                 float* top, std::vector<float>* fills, FitCount* count) {
  float standing_top = at.floor_z;
  int sunk = 0;
  const std::vector<const ColumnTri*> standing = Standing(tris, at, &standing_top, &sunk);
  if (count) {
    *count = FitCount();
    count->sunk = sunk;
  }
  if (top) *top = standing_top;
  if (fills) fills->clear();
  if (standing.empty() || !(standing_top > at.floor_z)) return {};
  const FitGrid grid = FitGridFor(at.x0, at.x1, at.y0, at.y1, at.floor_z, standing_top, params);
  const std::vector<float> cell = CellFills(standing, grid);
  if (fills) *fills = cell;
  std::vector<bool> kept(cell.size());
  for (size_t i = 0; i < cell.size(); ++i) kept[i] = cell[i] >= params.fill;
  CloseHoles(&kept, grid);
  const size_t many = static_cast<size_t>(std::count(kept.begin(), kept.end(), true));
  if (many && many >= params.whole * kept.size()) {  // solid all along: the box as it was
    FitBox whole;
    for (int k = 0; k < 3; ++k) {
      whole.lo[k] = grid.lo[k];
      whole.hi[k] = grid.hi[k];
    }
    return {whole};
  }
  std::vector<FitBox> out = MergeCells(kept, grid);
  const std::vector<FitBox> solid = SolidBoxes(standing, grid, kept, cell, params, count);
  out.insert(out.end(), solid.begin(), solid.end());
  return out;
}

void SideCoverage(const std::vector<ColumnTri>& tris, const Footprint& at, float top, float out[4]) {
  float joined_top = at.floor_z;
  const std::vector<const ColumnTri*> standing = Standing(tris, at, &joined_top);
  out[0] = Silhouette(standing, 0, at.y0, at.y1, at.floor_z, top, &out[2]);
  out[1] = Silhouette(standing, 1, at.x0, at.x1, at.floor_z, top, &out[3]);
}

}  // namespace data
