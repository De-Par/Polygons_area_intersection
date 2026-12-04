#pragma once

#include "polygons/polygon.hpp"

#include <QByteArray>
#include <QString>

#include <stdexcept>

namespace polygons::io {

inline constexpr int kMaxDocumentBytes = 4 * 1024 * 1024;
inline constexpr int kMaxDocumentPolygons = 256;
inline constexpr int kMaxDocumentPoints = 10000;

/// Import failure with a file or JSON field description
class DocumentError final : public std::runtime_error {
  public:
    explicit DocumentError(const QString& message);
};

/// Validate the whole document and preserve source point order
/// Throws DocumentError on invalid syntax, version or geometry
[[nodiscard]] std::vector<Polygon> parsePolygonDocument(const QByteArray& json);
/// Read a bounded UTF-8 file; throws DocumentError on read or validation failure
[[nodiscard]] std::vector<Polygon> readPolygonDocument(const QString& filename);

} // namespace polygons::io
