#include "ui/polygon_canvas.hpp"
#include "ui/editor_limits.hpp"
#include "ui/theme.hpp"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace polygons::ui {
namespace {

double gridStep(double span, double ticks) {
    // Choose 1/2/5 multiples of powers of ten for readable coordinate labels.
    const double raw = span / ticks;
    const double power = std::pow(10.0, std::floor(std::log10(raw)));
    const double fraction = raw / power;
    const double rounded = fraction <= 1.0   ? 1.0
                           : fraction <= 2.0 ? 2.0
                           : fraction <= 5.0 ? 5.0
                                             : 10.0;
    return rounded * power;
}

} // namespace

PolygonCanvas::PolygonCanvas(QWidget* parent) : QWidget(parent) {
    setObjectName("polygonCanvas");
    setMinimumSize(320, 220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName(tr("Polygon plot"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    qRegisterMetaType<Polygon>();
}

void PolygonCanvas::setScene(std::vector<PlotPolygon> polygons, Polygon intersection) {
    polygons_ = std::move(polygons);
    intersection_ = std::move(intersection);
    // Live model updates must not move the coordinate system underneath a drag.
    if (!drawing_ && !drag_) {
        fitScene();
    }
    update();
}

QRectF PolygonCanvas::plotRect() const {
    // Leave enough room for scientific notation and the current system font.
    const QFontMetrics metrics(font());
    const int left = std::max(68, metrics.horizontalAdvance("-1.000e+09") + 14);
    const int bottom = std::max(48, metrics.height() * 2 + 16);
    return QRectF(rect()).adjusted(left, metrics.height() + 6, -24, -bottom);
}

double PolygonCanvas::scale() const {
    const QRectF plot = plotRect();
    return std::min(plot.width() / spanX_, plot.height() / spanY_);
}

QPointF PolygonCanvas::toCanvas(const Point& point) const {
    const QPointF center = plotRect().center();
    return {center.x() + (point.x - centerX_) * scale(),
            center.y() - (point.y - centerY_) * scale()};
}

Point PolygonCanvas::fromCanvas(const QPointF& position) const {
    const QPointF center = plotRect().center();
    return {centerX_ + (position.x() - center.x()) / scale(),
            centerY_ - (position.y() - center.y()) / scale()};
}

void PolygonCanvas::fitScene() {
    if (drawing_ || drag_) {
        return;
    }
    double minX = std::numeric_limits<double>::infinity();
    double minY = minX;
    double maxX = -minX;
    double maxY = -minX;
    for (const auto& polygon : polygons_) {
        for (const Point& point : polygon.hull.points()) {
            minX = std::min(minX, point.x);
            maxX = std::max(maxX, point.x);
            minY = std::min(minY, point.y);
            maxY = std::max(maxY, point.y);
        }
    }
    if (std::isfinite(minX)) {
        centerX_ = minX + (maxX - minX) / 2.0;
        centerY_ = minY + (maxY - minY) / 2.0;
        spanX_ = std::max(maxX - minX, 1e-6) * 1.2;
        spanY_ = std::max(maxY - minY, 1e-6) * 1.2;
    } else {
        centerX_ = centerY_ = 0.0;
        spanX_ = spanY_ = 20.0;
    }
    update();
}

void PolygonCanvas::beginDrawing(const QColor& color) {
    cancelInteraction();
    draftColor_ = color;
    drawing_ = true;
    setCursor(Qt::CrossCursor);
    setFocus(Qt::OtherFocusReason);
    emit drawingChanged(true);
    notifyDraft();
}

bool PolygonCanvas::finishDrawing() {
    if (!drawing_ || !isEditablePolygon(draft_)) {
        return false;
    }
    Polygon polygon(std::move(draft_));
    draft_.clear();
    draftCursor_.reset();
    drawing_ = false;
    unsetCursor();
    emit drawingChanged(false);
    emit polygonCreated(std::move(polygon));
    notifyDraft();
    return true;
}

void PolygonCanvas::cancelInteraction() {
    if (drag_) {
        // Restore before releasing the viewport lock; the controller updates
        // the model synchronously and sends a fresh scene back to this widget.
        const Drag cancelled = *drag_;
        emit polygonEdited(cancelled.hit.row, cancelled.original);
        drag_.reset();
    }
    if (drawing_) {
        drawing_ = false;
        draft_.clear();
        draftCursor_.reset();
        emit drawingChanged(false);
        notifyDraft();
    }
    unsetCursor();
    update();
}

bool PolygonCanvas::isDrawing() const noexcept {
    return drawing_;
}
bool PolygonCanvas::isDragging() const noexcept {
    return drag_.has_value();
}
int PolygonCanvas::draftPointCount() const noexcept {
    return static_cast<int>(draft_.size());
}

PolygonCanvas::Hit PolygonCanvas::hitTest(const QPointF& position) const {
    if (!plotRect().contains(position)) {
        return {};
    }
    Hit closest;
    double distanceSquared = 9.0 * 9.0;
    // Hit the original point set, not the sorted hull. Interior points and
    // repeated closing vertices must still map to their model indices.
    for (auto polygon = polygons_.rbegin(); polygon != polygons_.rend(); ++polygon) {
        if (polygon->row < 0) {
            continue;
        }
        const auto& points = polygon->source.points();
        for (std::size_t i = 0; i < points.size(); ++i) {
            const QPointF delta = toCanvas(points[i]) - position;
            const double distance = delta.x() * delta.x() + delta.y() * delta.y();
            if (distance < distanceSquared) {
                closest = {polygon->row, static_cast<int>(i)};
                distanceSquared = distance;
            }
        }
    }
    if (closest.row >= 0) {
        return closest;
    }
    for (auto polygon = polygons_.rbegin(); polygon != polygons_.rend(); ++polygon) {
        if (polygon->row < 0) {
            continue;
        }
        QPolygonF outline;
        for (const Point& point : polygon->hull.points()) {
            outline.append(toCanvas(point));
        }
        if (outline.containsPoint(position, Qt::OddEvenFill)) {
            return {polygon->row, -1};
        }
    }
    return {};
}

void PolygonCanvas::updateDrag(const QPointF& position) {
    if (!drag_) {
        return;
    }
    const Point target = fromCanvas(position);
    const Point delta{target.x - drag_->anchor.x, target.y - drag_->anchor.y};
    auto points = drag_->original.points();
    const int vertex = drag_->hit.vertex;
    for (std::size_t i = 0; i < points.size(); ++i) {
        // Duplicate source entries share one visible handle and move together.
        if (vertex < 0 || points[i] == drag_->original.points()[static_cast<std::size_t>(vertex)]) {
            points[i].x += delta.x;
            points[i].y += delta.y;
        }
    }
    if (isEditablePolygon(points)) {
        const int row = drag_->hit.row;
        Polygon edited(std::move(points), drag_->original.name());
        emit polygonEdited(row, std::move(edited));
    }
}

void PolygonCanvas::addDraftPoint(const QPointF& position) {
    if (!plotRect().contains(position)) {
        return;
    }
    const Point point = fromCanvas(position);
    if (std::abs(point.x) > kCoordinateLimit || std::abs(point.y) > kCoordinateLimit) {
        return;
    }
    // A double click and a closing click should not add duplicate vertices.
    for (const Point& existing : draft_) {
        const QPointF delta = toCanvas(existing) - position;
        if (delta.x() * delta.x() + delta.y() * delta.y() < 4.0) {
            return;
        }
    }
    draft_.push_back(point);
    draftCursor_ = point;
    notifyDraft();
}

void PolygonCanvas::undoDraftPoint() {
    if (!draft_.empty()) {
        draft_.pop_back();
        notifyDraft();
    }
}

void PolygonCanvas::notifyDraft() {
    emit draftChanged(draftPointCount(), isEditablePolygon(draft_));
    update();
}

void PolygonCanvas::updateCursor(const QPointF& position) {
    if (drawing_) {
        setCursor(Qt::CrossCursor);
    } else if (drag_) {
        setCursor(Qt::ClosedHandCursor);
    } else {
        const Hit hit = hitTest(position);
        setCursor(hit.row < 0      ? Qt::ArrowCursor
                  : hit.vertex < 0 ? Qt::OpenHandCursor
                                   : Qt::SizeAllCursor);
    }
}

void PolygonCanvas::mousePressEvent(QMouseEvent* event) {
    setFocus(Qt::MouseFocusReason);
    if (drawing_) {
        if (event->button() == Qt::LeftButton) {
            if (draft_.size() >= 3 &&
                QLineF(toCanvas(draft_.front()), event->position()).length() <= 9.0) {
                finishDrawing();
            } else {
                addDraftPoint(event->position());
            }
        } else if (event->button() == Qt::RightButton) {
            undoDraftPoint();
        }
    } else if (event->button() == Qt::LeftButton) {
        const Hit hit = hitTest(event->position());
        for (const auto& polygon : polygons_) {
            if (hit.row >= 0 && polygon.row == hit.row) {
                drag_ = Drag{hit, polygon.source, fromCanvas(event->position())};
                break;
            }
        }
    }
    updateCursor(event->position());
    event->accept();
}

void PolygonCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (drawing_) {
        draftCursor_ = plotRect().contains(event->position())
                           ? std::optional<Point>(fromCanvas(event->position()))
                           : std::nullopt;
        update();
    } else {
        updateDrag(event->position());
    }
    updateCursor(event->position());
    event->accept();
}

void PolygonCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && drag_) {
        updateDrag(event->position());
        drag_.reset();
    }
    updateCursor(event->position());
    event->accept();
}

void PolygonCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    if (drawing_ && event->button() == Qt::LeftButton) {
        if (plotRect().contains(event->position())) {
            addDraftPoint(event->position());
            finishDrawing();
        }
    } else {
        mousePressEvent(event);
    }
}

void PolygonCanvas::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && (drawing_ || drag_)) {
        cancelInteraction();
    } else if (drawing_ && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        finishDrawing();
    } else if (drawing_ && event->key() == Qt::Key_Backspace) {
        undoDraftPoint();
    } else {
        QWidget::keyPressEvent(event);
        return;
    }
    event->accept();
}

void PolygonCanvas::focusOutEvent(QFocusEvent* event) {
    if (drag_) {
        cancelInteraction();
    }
    QWidget::focusOutEvent(event);
}

void PolygonCanvas::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);

    const QRectF plot = plotRect();
    const auto map = [this](const Point& point) { return toCanvas(point); };
    // A common scale preserves angles; Qt's downward Y axis is inverted.
    const double left = centerX_ - plot.width() / (2.0 * scale());
    const double right = centerX_ + plot.width() / (2.0 * scale());
    const double bottom = centerY_ - plot.height() / (2.0 * scale());
    const double top = centerY_ + plot.height() / (2.0 * scale());
    const double maxLabelWidth = fontMetrics().horizontalAdvance("-1.000e+09") + 16.0;
    const double ticks = std::clamp(
        std::min(plot.width() / maxLabelWidth, plot.height() / (fontMetrics().height() + 18.0)),
        2.0, 10.0);
    const double step = gridStep(std::max(right - left, top - bottom), ticks);
    const auto tickLabel = [step](double value) {
        return QString::number(std::abs(value) < step * 1e-8 ? 0.0 : value, 'g', 6);
    };
    // Derive each tick from its index instead of accumulating rounding error.
    const double firstX = std::ceil(left / step);
    for (int i = 0; i < 32; ++i) {
        const double x = (firstX + i) * step;
        if (x > right) {
            break;
        }
        const double screenX = map({x, centerY_}).x();
        painter.setPen(QColor("#edf0f6"));
        painter.drawLine(QPointF(screenX, plot.top()), QPointF(screenX, plot.bottom()));
        painter.setPen(QColor("#56657e"));
        const QString text = tickLabel(x);
        const double width = fontMetrics().horizontalAdvance(text) + 8.0;
        const double labelX = std::clamp(screenX - width / 2.0, 0.0, this->width() - width);
        painter.drawText(QRectF(labelX, plot.bottom() + 8, width, fontMetrics().height()),
                         Qt::AlignCenter, text);
    }
    const double firstY = std::ceil(bottom / step);
    for (int i = 0; i < 32; ++i) {
        const double y = (firstY + i) * step;
        if (y > top) {
            break;
        }
        const double screenY = map({centerX_, y}).y();
        painter.setPen(QColor("#edf0f6"));
        painter.drawLine(QPointF(plot.left(), screenY), QPointF(plot.right(), screenY));
        painter.setPen(QColor("#56657e"));
        painter.drawText(QRectF(0, screenY - fontMetrics().height() / 2.0, plot.left() - 12,
                                fontMetrics().height()),
                         Qt::AlignRight | Qt::AlignVCenter, tickLabel(y));
    }

    painter.setPen(QPen(QColor("#c1cadb"), 1));
    if (left <= 0.0 && right >= 0.0) {
        const double x = map({0, centerY_}).x();
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    if (bottom <= 0.0 && top >= 0.0) {
        const double y = map({centerX_, 0}).y();
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }

    painter.save();
    painter.setClipRect(plot);
    const auto drawPolygon = [&](const Polygon& polygon, const QColor& color, int alpha,
                                 double width) {
        QPolygonF outline;
        for (const Point& point : polygon.points()) {
            outline.append(map(point));
        }
        QColor fill = color;
        fill.setAlpha(alpha);
        painter.setBrush(fill);
        painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolygon(outline);
    };
    // Draw source fills first, then the shared area, and keep vertex markers on top.
    for (const auto& polygon : polygons_) {
        drawPolygon(polygon.hull, polygon.color, 22, 2.0);
    }
    if (!intersection_.empty()) {
        drawPolygon(intersection_, intersectionColor(), 90, 2.5);
    }
    for (const auto& polygon : polygons_) {
        painter.setPen(QPen(polygon.color, 1.5));
        painter.setBrush(Qt::white);
        const auto& points =
            polygon.source.empty() ? polygon.hull.points() : polygon.source.points();
        for (const Point& point : points) {
            painter.drawEllipse(map(point), 4.5, 4.5);
        }
    }
    if (drawing_) {
        const Polygon preview(convexHull(draft_));
        if (preview.points().size() >= 3) {
            drawPolygon(preview, draftColor_, 32, 2.0);
        } else if (preview.points().size() == 2) {
            painter.setPen(QPen(draftColor_, 2.0));
            painter.drawLine(map(preview.points()[0]), map(preview.points()[1]));
        }
        if (!draft_.empty() && draftCursor_) {
            painter.setPen(QPen(draftColor_, 1.0, Qt::DashLine));
            painter.drawLine(map(draft_.back()), map(*draftCursor_));
        }
        painter.setPen(QPen(draftColor_, 1.5));
        painter.setBrush(Qt::white);
        for (const Point& point : draft_) {
            painter.drawEllipse(map(point), 4.5, 4.5);
        }
        if (!draft_.empty()) {
            painter.setBrush(draftColor_);
            painter.drawEllipse(map(draft_.front()), 4.5, 4.5);
        }
    } else if (polygons_.empty()) {
        painter.setPen(QColor("#56657e"));
        painter.drawText(plot.adjusted(24, 24, -24, -24), Qt::AlignCenter | Qt::TextWordWrap,
                         tr("Add polygon to draw or enter coordinates\n\n"
                            "Import JSON… to load shapes from a file."));
    }
    painter.restore();
    painter.setPen(QColor("#a5afc1"));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(plot);
    painter.drawText(QRectF(plot.right() - 20, height() - fontMetrics().height() - 4, 20,
                            fontMetrics().height()),
                     Qt::AlignCenter, "X");
    painter.drawText(QRectF(plot.left() - 26, 0, 20, fontMetrics().height()), Qt::AlignCenter, "Y");
}

} // namespace polygons::ui
