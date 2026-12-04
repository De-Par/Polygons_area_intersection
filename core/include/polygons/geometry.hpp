#pragma once

#include "polygons/polygon.hpp"

namespace polygons {

inline constexpr double kGeometryEpsilon = 1e-9;

/// Counterclockwise hull from the smallest vertex, without a repeated closing point
/// Removes duplicates and collinear edge points; rejects nonfinite coordinates
[[nodiscard]] std::vector<Point> convexHull(std::vector<Point> points);

/// Intersect convex hulls; empty or degenerate input and boundary contact give an empty result
/// Validates every operand and leaves source points and names unchanged
[[nodiscard]] Polygon intersectPolygons(const std::vector<Polygon>& polygons);

} // namespace polygons
