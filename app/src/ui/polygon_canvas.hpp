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
    // Geometry is computed in the core; color is frontend-only presentation data.
    Polygon hull;
    QColor color;
    int row = -1;
    // Original point order is needed to edit source vertices, including interior points.
    Polygon source{};
};

/// Draws and edits a scene; changes are sent to the controller rather than owning model state.
class PolygonCanvas final : public QWidget {
    Q_OBJECT

  public:
    explicit PolygonCanvas(QWidget* parent = nullptr);
    /// Replace the complete scene with finite hulls computed by the core.
    void setScene(std::vector<PlotPolygon> polygons, Polygon intersection);

    /// Collect points in the current viewport without committing them to the model.
    void beginDrawing(const QColor& color);
    /// Emit one valid draft and leave drawing mode; incomplete drafts stay active.
    bool finishDrawing();
    /// Discard a draft or emit the original polygon to roll back an active drag.
    void cancelInteraction();
    /// Recenter visible hulls. Gestures lock the viewport until they end.
    void fitScene();
    [[nodiscard]] bool isDrawing() const noexcept;
    [[nodiscard]] bool isDragging() const noexcept;
    [[nodiscard]] int draftPointCount() const noexcept;
    /// World/screen transforms share one scale, including during live model updates.
    [[nodiscard]] QPointF toCanvas(const Point& point) const;
    [[nodiscard]] Point fromCanvas(const QPointF& position) const;

  signals:
    void polygonCreated(polygons::Polygon polygon);
    /// Source order and name are preserved; the row refers to the supplied scene.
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
        int vertex = -1; // A negative vertex index represents the polygon body.
    };
    struct Drag {
        Hit hit;
        Polygon original;
        Point anchor;
    };

    [[nodiscard]] QRectF plotRect() const;
    [[nodiscard]] double scale() const;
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

// Qt event transport belongs to the frontend; the core headers remain Qt-free.
Q_DECLARE_METATYPE(polygons::Polygon)
