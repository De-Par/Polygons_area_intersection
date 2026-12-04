#include "ui/polygon_list_view.hpp"

#include <QMouseEvent>

namespace polygons::ui {

PolygonListView::PolygonListView(QWidget* parent) : QListView(parent) {}

void PolygonListView::mousePressEvent(QMouseEvent* event) {
    const QModelIndex clicked = indexAt(event->position().toPoint());
    const auto groupModifiers = Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier;
    if (selectionModel() && event->button() == Qt::LeftButton &&
        !(event->modifiers() & groupModifiers) &&
        (!clicked.isValid() || selectionModel()->isSelected(clicked))) {
        selectionModel()->clear();
        clearingSelection_ = true;
        event->accept();
        return;
    }
    clearingSelection_ = false;
    QListView::mousePressEvent(event);
}

void PolygonListView::mouseReleaseEvent(QMouseEvent* event) {
    if (clearingSelection_ && event->button() == Qt::LeftButton) {
        clearingSelection_ = false;
        event->accept();
        return;
    }
    QListView::mouseReleaseEvent(event);
}

void PolygonListView::mouseMoveEvent(QMouseEvent* event) {
    if (clearingSelection_) {
        event->accept();
        return;
    }
    QListView::mouseMoveEvent(event);
}

void PolygonListView::mouseDoubleClickEvent(QMouseEvent* event) {
    // Treat the second press consistently rather than opening an unrelated editor.
    mousePressEvent(event);
}

} // namespace polygons::ui
