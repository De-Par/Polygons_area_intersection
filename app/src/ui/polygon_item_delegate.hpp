#pragma once

#include <QStyledItemDelegate>

class QListView;

namespace polygons::ui {

/// Wrap complete polygon names, including long unbroken words, to the list width.
class PolygonItemDelegate final : public QStyledItemDelegate {
  public:
    explicit PolygonItemDelegate(QListView* view);
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

  private:
    QListView* view_; // The parent view owns the delegate.
};

} // namespace polygons::ui
