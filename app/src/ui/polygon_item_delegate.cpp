#include "ui/polygon_item_delegate.hpp"

#include <QListView>
#include <QPainter>
#include <QStyle>
#include <QTextLayout>

#include <algorithm>
#include <cmath>

namespace polygons::ui {
namespace {

constexpr int kLeft = 32; // Color marker and its gap.
constexpr int kPadding = 8;

qreal layoutText(QTextLayout& layout, int width) {
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    qreal height = 0.0;
    layout.beginLayout();
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) {
            break;
        }
        line.setLineWidth(std::max(1, width - kLeft - kPadding));
        line.setPosition(QPointF(0, height));
        height += line.height();
    }
    layout.endLayout();
    return height;
}

QString layoutSource(const QStyleOptionViewItem& option) {
    // QTextLayout uses line separators rather than literal newline characters.
    QString text = option.text;
    text.replace('\n', QChar::LineSeparator);
    return text;
}

} // namespace

PolygonItemDelegate::PolygonItemDelegate(QListView* view)
    : QStyledItemDelegate(view), view_(view) {}

QSize PolygonItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                    const QModelIndex& index) const {
    QStyleOptionViewItem styled(option);
    initStyleOption(&styled, index);
    QTextLayout text(layoutSource(styled), styled.font);
    const int width = view_->viewport()->width();
    return {width, static_cast<int>(std::ceil(layoutText(text, width))) + kPadding * 2};
}

void PolygonItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                const QModelIndex& index) const {
    QStyleOptionViewItem styled(option);
    initStyleOption(&styled, index);
    QTextLayout text(layoutSource(styled), styled.font);
    layoutText(text, styled.rect.width());
    const QIcon icon = styled.icon;
    styled.text.clear();
    styled.icon = {};
    styled.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
    view_->style()->drawControl(QStyle::CE_ItemViewItem, &styled, painter, view_);

    painter->save();
    painter->setClipRect(styled.rect);
    const QPointF origin(styled.rect.left() + kLeft, styled.rect.top() + kPadding);
    const bool selected = styled.state.testFlag(QStyle::State_Selected);
    painter->setPen(QColor(selected ? "#253171" : "#26354d"));
    text.draw(painter, origin);
    // Keep geometry colors recognizable while editing temporarily disables the list.
    icon.paint(painter,
               QRect(styled.rect.left() + kPadding,
                     styled.rect.top() + kPadding + (styled.fontMetrics.height() - 16) / 2, 16, 16),
               Qt::AlignCenter, QIcon::Normal);
    painter->restore();
}

} // namespace polygons::ui
