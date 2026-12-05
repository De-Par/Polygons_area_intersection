#pragma once

#include "polygons/polygon.hpp"

#include <QColor>
#include <QWidget>

#include <optional>

class QKeyEvent;
class QMouseEvent;
class QFocusEvent;

namespace polygons::ui {

struct PlotPolygon {
    Polygon hull;
    QColor color;
    int row = -1;
    // Source order preserves vertex indices, including interior points
    Polygon source{};
};

/// Draws the scene and emits edits; the model owns polygon data
class PolygonCanvas final : public QWidget {
    Q_OBJECT

  public:
    explicit PolygonCanvas(QWidget* parent = nullptr);
    /// Replace the scene with finite hulls computed by the core
    void setScene(std::vector<PlotPolygon> polygons, Polygon intersection);

    /// Collect draft points without changing the model
    void beginDrawing(const QColor& color);
    /// Commit a valid draft; keep incomplete drafts active
    bool finishDrawing();
    /// Discard the draft or restore the polygon being dragged
    void cancelInteraction();
    /// Fit visible hulls when no gesture is active
    void fitScene();
    [[nodiscard]] bool isDrawing() const noexcept;
    [[nodiscard]] bool isDragging() const noexcept;
    [[nodiscard]] int draftPointCount() const noexcept;
    /// World/screen transforms use a uniform scale locked during gestures
    [[nodiscard]] QPointF toCanvas(const Point& point) const;
    [[nodiscard]] Point fromCanvas(const QPointF& position) const;

  signals:
    void polygonCreated(polygons::Polygon polygon);
    /// Preserves source order and name; row identifies the model entry in the scene
    void polygonEdited(int row, polygons::Polygon polygon);
    void drawingChanged(bool drawing);
    void draftChanged(int count, bool canFinish);

  protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

  private:
    struct Hit {
        int row = -1;
        int vertex = -1; // Negative means the polygon body
    };
    struct Drag {
        Hit hit;
        Polygon original;
        Point anchor;
    };

    [[nodiscard]] QRectF plotRect() const;
    [[nodiscard]] double scale(const QRectF& plot) const;
    [[nodiscard]] Hit hitTest(const QPointF& position) const;
    void updateDrag(const QPointF& position);
    void addDraftPoint(const QPointF& position);
    void undoDraftPoint();
    void notifyDraft();
    void updateCursor(const QPointF& position);

    std::vector<PlotPolygon> polygons_;
    Polygon intersection_;
    double centerX_ = 0.0;
    double centerY_ = 0.0;
    double spanX_ = 20.0;
    double spanY_ = 20.0;
    std::optional<Drag> drag_;
    bool drawing_ = false;
    std::vector<Point> draft_;
    std::optional<Point> draftCursor_;
    QColor draftColor_;
};

} // namespace polygons::ui

Q_DECLARE_METATYPE(polygons::Polygon)
