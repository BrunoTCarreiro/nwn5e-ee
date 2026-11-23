#include "data/tile_columns.h"

#include <algorithm>

namespace data {

float StandingTop(const std::vector<ColumnTri>& tris, float x0, float x1, float y0, float y1, float floor_z) {
  struct Span {
    float lo, hi;
  };
  std::vector<Span> spans;
  const float ax0 = x0 + kColumnMargin, ax1 = x1 - kColumnMargin;
  const float ay0 = y0 + kColumnMargin, ay1 = y1 - kColumnMargin;
  for (const ColumnTri& t : tris) {
    const float cx = (t.a[0] + t.b[0] + t.c[0]) / 3.0f, cy = (t.a[1] + t.b[1] + t.c[1]) / 3.0f;
    if (cx < ax0 || cx > ax1 || cy < ay0 || cy > ay1) continue;
    spans.push_back(Span{std::min({t.a[2], t.b[2], t.c[2]}), std::max({t.a[2], t.b[2], t.c[2]})});
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
  float top = floor_z;
  for (const Span& s : spans) {
    if (s.lo > top + kColumnGap) break;  // floating over it: an arch's span, a ceiling
    top = std::max(top, s.hi);
  }
  return top;
}

}  // namespace data
