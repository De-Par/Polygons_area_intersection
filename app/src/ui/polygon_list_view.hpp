#pragma once

#include <QListView>

namespace polygons::ui {

/// Plain clicks toggle a focused subset off; modified clicks retain Qt's group selection.
class PolygonListView final : public QListView {
  public:
    explicit PolygonListView(QWidget* parent = nullptr);

  protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

  private:
    bool clearingSelection_ = false;
};

} // namespace polygons::ui
