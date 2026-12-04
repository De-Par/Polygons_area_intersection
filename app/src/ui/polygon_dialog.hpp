#pragma once

#include "polygons/polygon.hpp"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace polygons::ui {

/// A modal value editor; cancellation never mutates the source polygon.
class PolygonDialog final : public QDialog {
    Q_OBJECT

  public:
    explicit PolygonDialog(const Polygon& polygon = {}, QWidget* parent = nullptr);
    /// Read the edited value after exec() returns QDialog::Accepted.
    [[nodiscard]] const Polygon& polygon() const noexcept;

    /// Commit the active cell and validate all coordinates before closing.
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
