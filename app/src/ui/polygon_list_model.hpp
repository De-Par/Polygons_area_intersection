#pragma once

#include "polygons/polygon.hpp"

#include <QAbstractListModel>

namespace polygons::ui {

/// The single source of truth for polygon data shown by the list and canvas.
class PolygonListModel final : public QAbstractListModel {
    Q_OBJECT

  public:
    explicit PolygonListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    bool removeRows(int row, int count, const QModelIndex& parent = {}) override;

    /// Mutations require finite, nondegenerate point sets validated by the editor.
    void addPolygon(Polygon polygon);
    /// Append a validated document in one model notification and one scene refresh.
    void addPolygons(std::vector<Polygon> polygons);
    /// Throws std::out_of_range for an invalid row.
    void replacePolygon(int row, Polygon polygon);
    /// Read-only access; throws std::out_of_range for an invalid row.
    [[nodiscard]] const Polygon& polygonAt(int row) const;

  private:
    std::vector<Polygon> polygons_;
};

} // namespace polygons::ui
