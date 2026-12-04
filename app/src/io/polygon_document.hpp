#pragma once

#include "polygons/polygon.hpp"

#include <QByteArray>
#include <QString>

#include <stdexcept>

namespace polygons::io {

inline constexpr int kMaxDocumentBytes = 4 * 1024 * 1024;
inline constexpr int kMaxDocumentPolygons = 256;
inline constexpr int kMaxDocumentPoints = 10000;

/// A readable file/field error. Parsing never changes the application's model.
class DocumentError final : public std::runtime_error {
  public:
    explicit DocumentError(const QString& message);
};

/// Read the complete, versioned UTF-8 JSON document before returning source points.
/// Throws DocumentError for invalid syntax, unsupported versions or invalid geometry.
[[nodiscard]] std::vector<Polygon> parsePolygonDocument(const QByteArray& json);
[[nodiscard]] std::vector<Polygon> readPolygonDocument(const QString& filename);

} // namespace polygons::io
