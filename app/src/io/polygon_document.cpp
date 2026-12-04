#include "io/polygon_document.hpp"
#include "ui/editor_limits.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <algorithm>
#include <cmath>
#include <utility>

namespace polygons::io {
namespace {

[[noreturn]] void fail(const QString& field, const QString& message) {
    throw DocumentError(field + ": " + message);
}

void checkKeys(const QJsonObject& object, const QStringList& allowed, const QString& field) {
    for (auto entry = object.begin(); entry != object.end(); ++entry) {
        if (!allowed.contains(entry.key())) {
            fail(field + "." + entry.key(), "unknown field");
        }
    }
}

double coordinate(const QJsonValue& value, const QString& field) {
    if (!value.isDouble() || !std::isfinite(value.toDouble()) ||
        std::abs(value.toDouble()) > ui::kCoordinateLimit) {
        fail(field, "expected a finite number between -1e9 and 1e9");
    }
    return value.toDouble();
}

} // namespace

DocumentError::DocumentError(const QString& message) : std::runtime_error(message.toStdString()) {}

std::vector<Polygon> parsePolygonDocument(const QByteArray& json) {
    if (json.size() > kMaxDocumentBytes) {
        throw DocumentError("The file exceeds the 4 MiB limit.");
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError) {
        throw DocumentError(
            QString("JSON at byte %1: %2").arg(error.offset).arg(error.errorString()));
    }
    if (!document.isObject()) {
        fail("$", "expected an object");
    }
    const QJsonObject root = document.object();
    checkKeys(root, {"format", "version", "polygons"}, "$");
    if (!root.value("format").isString() || root.value("format").toString() != "polygons") {
        fail("$.format", "expected \"polygons\"");
    }
    if (!root.value("version").isDouble() || root.value("version").toDouble() != 1.0) {
        fail("$.version", "only version 1 is supported");
    }
    if (!root.value("polygons").isArray()) {
        fail("$.polygons", "expected an array");
    }
    const QJsonArray entries = root.value("polygons").toArray();
    if (entries.isEmpty() || entries.size() > kMaxDocumentPolygons) {
        fail("$.polygons", "expected 1 to 256 polygons");
    }

    std::vector<Polygon> polygons;
    polygons.reserve(static_cast<std::size_t>(entries.size()));
    int totalPoints = 0;
    for (int i = 0; i < entries.size(); ++i) {
        const QString field = QString("$.polygons[%1]").arg(i);
        if (!entries[i].isObject()) {
            fail(field, "expected an object");
        }
        const QJsonObject entry = entries[i].toObject();
        checkKeys(entry, {"name", "points"}, field);
        QString name = QString("Polygon %1").arg(i + 1);
        if (entry.contains("name")) {
            if (!entry.value("name").isString()) {
                fail(field + ".name", "expected a string");
            }
            name = entry.value("name").toString().trimmed();
            const bool control = std::any_of(name.cbegin(), name.cend(), [](QChar character) {
                const auto code = character.unicode();
                return code < 0x20 || code == 0x7f || code == 0x2028 || code == 0x2029;
            });
            if (name.isEmpty() || name.size() > 80 || control) {
                fail(field + ".name", "use 1 to 80 characters without control characters");
            }
        }
        if (!entry.value("points").isArray()) {
            fail(field + ".points", "expected an array of [x, y] pairs");
        }
        const QJsonArray pairs = entry.value("points").toArray();
        if (pairs.size() > kMaxDocumentPoints - totalPoints) {
            fail(field + ".points", "the document exceeds 10000 points");
        }
        totalPoints += static_cast<int>(pairs.size());
        std::vector<Point> points;
        points.reserve(static_cast<std::size_t>(pairs.size()));
        for (int p = 0; p < pairs.size(); ++p) {
            const QString pointField = field + QString(".points[%1]").arg(p);
            if (!pairs[p].isArray() || pairs[p].toArray().size() != 2) {
                fail(pointField, "expected exactly two numbers: [x, y]");
            }
            const QJsonArray pair = pairs[p].toArray();
            points.push_back(
                {coordinate(pair[0], pointField + "[0]"), coordinate(pair[1], pointField + "[1]")});
        }
        if (!ui::isEditablePolygon(points)) {
            fail(field + ".points", "use at least three distinct, noncollinear points");
        }
        // Retain source order and interior points for subsequent mouse/table editing.
        polygons.emplace_back(std::move(points), name.toStdString());
    }
    return polygons;
}

std::vector<Polygon> readPolygonDocument(const QString& filename) {
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        throw DocumentError(file.errorString());
    }
    // Bound the read itself, including for files whose size changes while reading.
    const QByteArray json = file.read(kMaxDocumentBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        throw DocumentError(file.errorString());
    }
    return parsePolygonDocument(json);
}

} // namespace polygons::io
