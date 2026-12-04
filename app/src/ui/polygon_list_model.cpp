#include "ui/polygon_list_model.hpp"
#include "polygons/geometry.hpp"
#include "ui/theme.hpp"

#include <QIcon>
#include <QPainter>
#include <QPixmap>

#include <iterator>
#include <utility>

namespace polygons::ui {

PolygonListModel::PolygonListModel(QObject* parent) : QAbstractListModel(parent) {}

int PolygonListModel::rowCount(const QModelIndex& parent) const {
    // This is a flat list: indexes never have children.
    return parent.isValid() ? 0 : static_cast<int>(polygons_.size());
}

QVariant PolygonListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.column() != 0 || index.row() < 0 ||
        index.row() >= rowCount()) {
        return {};
    }
    const Polygon& polygon = polygonAt(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return tr("%1\n%2 points")
            .arg(QString::fromStdString(polygon.name()))
            .arg(polygon.points().size());
    case Qt::ToolTipRole:
        return tr("<p>%1</p><p>Convex hull area: %2</p>")
            .arg(QString::fromStdString(polygon.name()).toHtmlEscaped())
            .arg(Polygon(convexHull(polygon.points())).area(), 0, 'g', 17);
    case Qt::DecorationRole: {
        QPixmap marker(16, 16);
        marker.fill(Qt::transparent);
        QPainter painter(&marker);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(polygonColor(static_cast<std::size_t>(index.row())));
        painter.drawEllipse(QRectF(3, 3, 10, 10));
        return QIcon(marker);
    }
    default:
        return {};
    }
}

void PolygonListModel::addPolygon(Polygon polygon) {
    std::vector<Polygon> batch;
    batch.push_back(std::move(polygon));
    addPolygons(std::move(batch));
}

void PolygonListModel::addPolygons(std::vector<Polygon> polygons) {
    if (polygons.empty()) {
        return;
    }
    // Allocate before notifying Qt so allocation failure cannot leave an open change.
    polygons_.reserve(polygons_.size() + polygons.size());
    const int first = rowCount();
    const int last = first + static_cast<int>(polygons.size()) - 1;
    // Notify views before changing storage and after it is consistent again.
    beginInsertRows({}, first, last);
    polygons_.insert(polygons_.end(), std::make_move_iterator(polygons.begin()),
                     std::make_move_iterator(polygons.end()));
    endInsertRows();
}

void PolygonListModel::replacePolygon(int row, Polygon polygon) {
    polygons_.at(static_cast<std::size_t>(row)) = std::move(polygon);
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed);
}

bool PolygonListModel::removeRows(int row, int count, const QModelIndex& parent) {
    if (parent.isValid() || row < 0 || count <= 0 || row > rowCount() - count) {
        return false;
    }
    beginRemoveRows({}, row, row + count - 1);
    polygons_.erase(polygons_.begin() + row, polygons_.begin() + row + count);
    endRemoveRows();
    // Row numbers determine colors, so refresh markers after a deletion.
    if (row < rowCount()) {
        emit dataChanged(index(row), index(rowCount() - 1), {Qt::DecorationRole});
    }
    return true;
}

const Polygon& PolygonListModel::polygonAt(int row) const {
    return polygons_.at(static_cast<std::size_t>(row));
}

} // namespace polygons::ui
