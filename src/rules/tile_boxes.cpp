#include "rules/tile_boxes.h"

#include <ctype.h>

#include <sstream>

namespace rules {

bool ParseTileBoundsLine(const std::string& line, std::string* model, ModelBounds* bounds) {
  const size_t first = line.find_first_not_of(" \t");
  if (first == std::string::npos || line[first] == '#') return false;
  std::istringstream in(line);
  std::string name;
  ModelBounds b;
  if (!(in >> name >> b.lo[0] >> b.hi[0] >> b.lo[1] >> b.hi[1] >> b.lo[2] >> b.hi[2])) return false;
  for (int k = 0; k < 3; ++k) {
    if (!(b.hi[k] >= b.lo[k])) return false;
  }
  if (!BoundsCount(b)) return false;
  for (char& c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  *model = name;
  *bounds = b;
  return true;
}

bool FootprintBox(float x0, float x1, float y0, float y1, float floor_z, float top, ModelBounds* out) {
  if (!(x1 > x0) || !(y1 > y0) || !(top - floor_z >= kCoverMinHeight)) return false;
  out->lo[0] = x0;
  out->hi[0] = x1;
  out->lo[1] = y0;
  out->hi[1] = y1;
  out->lo[2] = floor_z;
  out->hi[2] = top;
  return true;
}

void TilePoint(float x, float y, float z, int orientation, float cx, float cy, float tz, float out[3]) {
  int k = orientation % 4;
  if (k < 0) k += 4;
  for (int i = 0; i < k; ++i) {
    const float turned = -y;
    y = x;
    x = turned;
  }
  out[0] = cx + x;
  out[1] = cy + y;
  out[2] = tz + z;
}

ObjectBox TileBox(const ModelBounds& bounds, int orientation, float cx, float cy, float tz) {
  float a[3], b[3];
  TilePoint(bounds.lo[0], bounds.lo[1], bounds.lo[2], orientation, cx, cy, tz, a);
  TilePoint(bounds.hi[0], bounds.hi[1], bounds.hi[2], orientation, cx, cy, tz, b);
  ModelBounds placed;
  for (int k = 0; k < 3; ++k) {
    placed.lo[k] = a[k] < b[k] ? a[k] : b[k];
    placed.hi[k] = a[k] < b[k] ? b[k] : a[k];
  }
  // Square to the axes, facing north: the area's own box (BoxOf with the bounds centred at the origin).
  const float mid[3] = {(placed.lo[0] + placed.hi[0]) / 2, (placed.lo[1] + placed.hi[1]) / 2, placed.lo[2]};
  ModelBounds local;
  for (int k = 0; k < 2; ++k) {
    local.lo[k] = placed.lo[k] - mid[k];
    local.hi[k] = placed.hi[k] - mid[k];
  }
  local.lo[2] = 0.0f;
  local.hi[2] = placed.hi[2] - placed.lo[2];
  return BoxOf(local, mid[0], mid[1], mid[2], 0.0f, 1.0f, 1.0f);
}

}  // namespace rules
