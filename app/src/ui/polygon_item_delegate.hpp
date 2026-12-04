#pragma once

#include <QStyledItemDelegate>

class QListView;

namespace polygons::ui {

/// Wrap names to the list width, including words without spaces
class PolygonItemDelegate final : public QStyledItemDelegate {
  public:
    explicit PolygonItemDelegate(QListView* view);
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

  private:
    QListView* view_; // The parent view owns the delegate
};

} // namespace polygons::ui
