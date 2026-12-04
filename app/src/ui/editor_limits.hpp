#pragma once

#include "polygons/geometry.hpp"

#include <algorithm>
#include <cmath>

namespace polygons::ui {

inline constexpr double kCoordinateLimit = 1e9;

/// Frontend limits: finite coordinates within ±1e9 and a two-dimensional hull
inline bool isEditablePolygon(const std::vector<Point>& points) {
    const bool bounded = std::all_of(points.begin(), points.end(), [](const Point& point) {
        return std::isfinite(point.x) && std::isfinite(point.y) &&
               std::abs(point.x) <= kCoordinateLimit && std::abs(point.y) <= kCoordinateLimit;
    });
    return bounded && convexHull(points).size() >= 3;
}

} // namespace polygons::ui
