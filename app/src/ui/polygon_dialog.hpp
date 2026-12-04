#pragma once

#include "polygons/polygon.hpp"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace polygons::ui {

/// Edits a copy; cancellation leaves the source unchanged
class PolygonDialog final : public QDialog {
    Q_OBJECT

  public:
    explicit PolygonDialog(const Polygon& polygon = {}, QWidget* parent = nullptr);
    /// Edited value, available after acceptance
    [[nodiscard]] const Polygon& polygon() const noexcept;

    /// Commit the active cell and validate all coordinates before closing
    void accept() override;

  private:
    void addPoint(const Point* point = nullptr);
    void removeSelectedPoints();
    void showError(const QString& message);

    QLineEdit* nameEdit_;
    QTableWidget* pointTable_;
    QLabel* errorLabel_;
    QPushButton* removeButton_;
    Polygon result_;
};

} // namespace polygons::ui
