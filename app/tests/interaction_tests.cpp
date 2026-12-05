#include "polygons/geometry.hpp"
#include "test_support.hpp"
#include "ui/main_window.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_list_model.hpp"

#include <QApplication>
#include <QFocusEvent>
#include <QLabel>
#include <QListView>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include <cmath>

using namespace polygons;
using namespace polygons::ui;
using polygons::tests::chooseCreation;
using polygons::tests::polygonModel;
using polygons::tests::showWidget;

namespace {

// Preserve fractional positions and button state to match real mouse events
void mouse(PolygonCanvas& canvas, QEvent::Type type, const QPointF& position,
           Qt::MouseButton button, Qt::MouseButtons buttons) {
    const QPointF global = QPointF(canvas.mapToGlobal(QPoint())) + position;
    QMouseEvent event(type, position, global, button, buttons, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &event);
}

void press(PolygonCanvas& canvas, const QPointF& position) {
    mouse(canvas, QEvent::MouseButtonPress, position, Qt::LeftButton, Qt::LeftButton);
}

void move(PolygonCanvas& canvas, const QPointF& position) {
    mouse(canvas, QEvent::MouseMove, position, Qt::NoButton, Qt::LeftButton);
}

void release(PolygonCanvas& canvas, const QPointF& position) {
    mouse(canvas, QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton);
}

void click(PolygonCanvas& canvas, const Point& point) {
    const QPointF position = canvas.toCanvas(point);
    press(canvas, position);
    release(canvas, position);
}

bool near(const Point& actual, const Point& expected) {
    return std::abs(actual.x - expected.x) < 1e-8 && std::abs(actual.y - expected.y) < 1e-8;
}

const Polygon square({{0, 0}, {4, 0}, {4, 4}, {0, 4}}, "Square");

} // namespace

class InteractionTests final : public QObject {
    Q_OBJECT

  private slots:
    void canvasCoordinatesRoundTrip_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<double>("offset");
        QTest::newRow("landscape") << QSize(800, 360) << 0.0;
        QTest::newRow("portrait") << QSize(360, 800) << 0.0;
        QTest::newRow("large-positive") << QSize(640, 480) << 1e9;
        QTest::newRow("large-negative") << QSize(640, 480) << -1e9;
    }

    void canvasCoordinatesRoundTrip() {
        QFETCH(QSize, size);
        QFETCH(double, offset);
        PolygonCanvas canvas;
        canvas.resize(size);
        const Polygon shape({{offset - 4, offset - 2},
                             {offset + 4, offset - 2},
                             {offset + 4, offset + 2},
                             {offset - 4, offset + 2}});
        canvas.setScene({{shape, polygonColor(0)}}, {});
        for (const Point& point : shape.points()) {
            const QPointF screen = canvas.toCanvas(point);
            QVERIFY(canvas.rect().contains(screen.toPoint()));
            const Point restored = canvas.fromCanvas(screen);
            QVERIFY(std::abs(restored.x - point.x) <= 1e-6);
            QVERIFY(std::abs(restored.y - point.y) <= 1e-6);
        }
        const QPointF center = canvas.toCanvas({offset, offset});
        const QPointF x = canvas.toCanvas({offset + 1, offset});
        const QPointF y = canvas.toCanvas({offset, offset + 1});
        QVERIFY(std::abs((x.x() - center.x()) - (center.y() - y.y())) < 1e-8);
    }

    void focusLossRestoresDragAndReleaseKeepsOriginal() {
        MainWindow window;
        polygonModel(window)->addPolygon(square);
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF start = canvas->toCanvas({0, 0});
        const QPointF target = canvas->toCanvas({-1, -1});
        press(*canvas, start);
        move(*canvas, target);
        QVERIFY(canvas->isDragging());
        QVERIFY(polygonModel(window)->polygonAt(0).points() != square.points());
        QFocusEvent event(QEvent::FocusOut, Qt::OtherFocusReason);
        QApplication::sendEvent(canvas, &event);
        QVERIFY(!canvas->isDragging());
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        QCOMPARE(canvas->toCanvas({0, 0}), start);
        release(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 16.0);
    }

    void sceneChangesAndFitKeepDraftViewportLocked() {
        PolygonCanvas canvas;
        canvas.resize(640, 480);
        canvas.setScene({{square, polygonColor(0)}}, {});
        showWidget(canvas);
        const QPointF origin = canvas.toCanvas({0, 0});
        const QPointF vertex = canvas.toCanvas({4, 4});
        canvas.beginDrawing(polygonColor(1));
        click(canvas, {1, 1});
        const Polygon distant({{100, 100}, {104, 100}, {100, 104}});
        canvas.setScene({{distant, polygonColor(0)}}, {});
        canvas.fitScene();
        QCOMPARE(canvas.toCanvas({0, 0}), origin);
        QCOMPARE(canvas.toCanvas({4, 4}), vertex);
        QCOMPARE(canvas.draftPointCount(), 1);
        QVERIFY(canvas.isDrawing());
        canvas.cancelInteraction();
        canvas.fitScene();
        QVERIFY(canvas.toCanvas({0, 0}) != origin);
        QCOMPARE(canvas.draftPointCount(), 0);
    }

    void createsPolygonOnCanvasAndPreservesClickOrder() {
        MainWindow window;
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        auto* finish = window.findChild<QPushButton*>("finishButton");
        const QRect canvasBounds = canvas->geometry();
        chooseCreation(window, "drawPolygonAction");
        QApplication::processEvents();
        QVERIFY(canvas->isDrawing());
        QCOMPARE(canvas->geometry(), canvasBounds);
        QVERIFY(!window.findChild<PolygonDialog*>());
        QVERIFY(!window.findChild<QListView*>("polygonList")->isEnabled());
        QVERIFY(!window.findChild<QPushButton*>("addButton")->isEnabled());
        QVERIFY(!finish->isEnabled());

        const std::vector<Point> points{{-4, -3}, {5, -3}, {0, 5}, {0, 0}};
        for (const Point& point : points) {
            click(*canvas, point);
        }
        QCOMPARE(canvas->draftPointCount(), 4);
        QCOMPARE(polygonModel(window)->rowCount(), 0); // Drafts do not change stored data
        QVERIFY(finish->isEnabled());
        const QString screenshot = qEnvironmentVariable("POLYGONS_SCREENSHOT_PATH");
        if (!screenshot.isEmpty()) {
            QVERIFY(window.grab().save(screenshot));
        }
        QTest::mouseClick(finish, Qt::LeftButton);
        QVERIFY(!canvas->isDrawing());
        QCOMPARE(polygonModel(window)->rowCount(), 1);
        const Polygon& created = polygonModel(window)->polygonAt(0);
        QCOMPARE(created.name(), std::string("Polygon 1"));
        QCOMPARE(created.points().size(), points.size());
        for (std::size_t i = 0; i < points.size(); ++i) {
            QVERIFY(near(created.points()[i], points[i]));
        }
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 36.0) < 1e-8);
        QVERIFY(finish->isHidden());
        QVERIFY(window.findChild<QListView*>("polygonList")->isEnabled());
        QVERIFY(window.findChild<QPushButton*>("addButton")->isEnabled());
    }

    void validatesDraftAndSupportsUndoAndCancellation() {
        MainWindow window;
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        auto* finish = window.findChild<QPushButton*>("finishButton");
        chooseCreation(window, "drawPolygonAction");
        click(*canvas, {-6, 0});
        click(*canvas, {0, 0});
        click(*canvas, {6, 0});
        QVERIFY(!finish->isEnabled());
        QTest::keyClick(canvas, Qt::Key_Return);
        QVERIFY(canvas->isDrawing());
        QCOMPARE(polygonModel(window)->rowCount(), 0);
        QTest::keyClick(canvas, Qt::Key_Backspace);
        QCOMPARE(canvas->draftPointCount(), 2);
        click(*canvas, {0, 4});
        QVERIFY(finish->isEnabled());
        QTest::mouseClick(canvas, Qt::RightButton, Qt::NoModifier, canvas->rect().center());
        QCOMPARE(canvas->draftPointCount(), 2);
        QVERIFY(!finish->isEnabled());
        window.findChild<QPushButton*>("cancelDrawingButton")->click();
        QVERIFY(!canvas->isDrawing());
        QCOMPARE(canvas->draftPointCount(), 0);
        QCOMPARE(polygonModel(window)->rowCount(), 0);

        chooseCreation(window, "drawPolygonAction");
        click(*canvas, {-3, -3});
        click(*canvas, {3, -3});
        click(*canvas, {0, 3});
        QTest::keyClick(canvas, Qt::Key_Return);
        QCOMPARE(polygonModel(window)->rowCount(), 1);
        const auto original = polygonModel(window)->polygonAt(0).points();
        chooseCreation(window, "drawPolygonAction");
        click(*canvas, {0, 0});
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(!canvas->isDrawing());
        QCOMPARE(polygonModel(window)->rowCount(), 1);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == original);
    }

    void finishesByClosingClickOrDoubleClick() {
        PolygonCanvas canvas;
        canvas.resize(640, 480);
        showWidget(canvas);
        QSignalSpy created(&canvas, &PolygonCanvas::polygonCreated);
        canvas.beginDrawing(polygonColor(0));
        click(canvas, {-4, -4});
        click(canvas, {4, -4});
        click(canvas, {0, 4});
        click(canvas, {-4, -4});
        QCOMPARE(created.count(), 1);
        QCOMPARE(qvariant_cast<Polygon>(created[0][0]).points().size(), std::size_t(3));

        canvas.beginDrawing(polygonColor(1));
        click(canvas, {-4, -4});
        click(canvas, {4, -4});
        click(canvas, {0, 4});
        mouse(canvas, QEvent::MouseButtonDblClick, canvas.toCanvas({0, 4}), Qt::LeftButton,
              Qt::LeftButton);
        release(canvas, canvas.toCanvas({0, 4}));
        QCOMPARE(created.count(), 2);
        QCOMPARE(qvariant_cast<Polygon>(created[1][0]).points().size(), std::size_t(3));
        QVERIFY(!canvas.isDrawing());
    }

    void ignoresClicksOutsidePlotAndDuplicateDraftPoints() {
        PolygonCanvas canvas;
        canvas.resize(640, 480);
        showWidget(canvas);
        canvas.beginDrawing(polygonColor(0));
        QTest::mouseClick(&canvas, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QCOMPARE(canvas.draftPointCount(), 0);
        click(canvas, {0, 0});
        click(canvas, {0, 0});
        QCOMPARE(canvas.draftPointCount(), 1);
        QTest::keyClick(&canvas, Qt::Key_Backspace);
        QTest::keyClick(&canvas, Qt::Key_Backspace);
        QCOMPARE(canvas.draftPointCount(), 0);
        QVERIFY(!canvas.finishDrawing());
        click(canvas, {-4, -4});
        click(canvas, {4, -4});
        click(canvas, {0, 4});
        mouse(canvas, QEvent::MouseButtonDblClick, {5, 5}, Qt::LeftButton, Qt::LeftButton);
        QVERIFY(canvas.isDrawing());
        QCOMPARE(canvas.draftPointCount(), 3);
    }

    void movesSourceVertexAndCoincidentEntriesWithoutJumping() {
        MainWindow window;
        const Polygon original({{4, 4}, {0, 0}, {4, 0}, {0, 4}, {0, 0}, {2, 2}}, "Ordered");
        polygonModel(window)->addPolygon(original);
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF origin = canvas->toCanvas({0, 0});
        const QPointF offset(2, -1); // Grab near the handle, not exactly at its center
        const QPointF target = canvas->toCanvas({-1, -1}) + offset;
        press(*canvas, origin + offset);
        QVERIFY(canvas->isDragging());
        move(*canvas, target);
        QCOMPARE(canvas->toCanvas({0, 0}), origin); // Model refresh keeps the viewport fixed
        const auto edited = polygonModel(window)->polygonAt(0).points();
        for (std::size_t i = 0; i < edited.size(); ++i) {
            QVERIFY(near(edited[i], i == 1 || i == 4 ? Point{-1, -1} : original.points()[i]));
        }
        QCOMPARE(polygonModel(window)->polygonAt(0).name(), original.name());
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 20.0) < 1e-8);
        release(*canvas, target);
        QVERIFY(!canvas->isDragging());
        QCOMPARE(canvas->toCanvas({0, 0}), origin);
    }

    void movesInteriorPointIntoNewHull() {
        MainWindow window;
        polygonModel(window)->addPolygon(
            Polygon({{0, 0}, {4, 0}, {4, 4}, {0, 4}, {2, 2}}, "Interior"));
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF target = canvas->toCanvas({5, 2});
        press(*canvas, canvas->toCanvas({2, 2}));
        move(*canvas, target);
        QVERIFY(near(polygonModel(window)->polygonAt(0).points()[4], {5, 2}));
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 18.0) < 1e-8);
        release(*canvas, target);
        window.findChild<QPushButton*>("fitButton")->click();
        QVERIFY(canvas->rect().contains(canvas->toCanvas({5, 2}).toPoint()));
    }

    void translatesShapeAndUpdatesSharedAreaDuringDrag() {
        MainWindow window;
        polygonModel(window)->addPolygon(square);
        const Polygon moving({{2, 0}, {6, 0}, {6, 4}, {2, 4}}, "Moving");
        polygonModel(window)->addPolygon(moving);
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        auto* area = window.findChild<QLabel*>("areaValue");
        QCOMPARE(area->text().toDouble(), 8.0);
        const QPointF start = canvas->toCanvas({5, 2});
        const QPointF target = canvas->toCanvas({6, 2});
        press(*canvas, start);
        move(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        for (std::size_t i = 0; i < moving.points().size(); ++i) {
            const Point expected{moving.points()[i].x + 1.0, moving.points()[i].y};
            QVERIFY(near(polygonModel(window)->polygonAt(1).points()[i], expected));
        }
        QCOMPARE(polygonModel(window)->polygonAt(1).name(), moving.name());
        QVERIFY(std::abs(area->text().toDouble() - 4.0) < 1e-8);
        QCOMPARE(canvas->toCanvas({5, 2}), start);
        canvas->fitScene();
        QCOMPARE(canvas->toCanvas({5, 2}), start);
        release(*canvas, target);
        QCOMPARE(canvas->toCanvas({5, 2}), start);
        window.findChild<QPushButton*>("fitButton")->click();
        QVERIFY(canvas->toCanvas({5, 2}) != start);
    }

    void escapeRestoresGeometryAndKeepsSelection() {
        MainWindow window;
        polygonModel(window)->addPolygon(square);
        showWidget(window);
        auto* list = window.findChild<QListView*>("polygonList");
        list->selectionModel()->select(polygonModel(window)->index(0), QItemSelectionModel::Select);
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF origin = canvas->toCanvas({0, 0});
        const QPointF target = canvas->toCanvas({-2, 0});
        press(*canvas, origin);
        move(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() != square.points());
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(!canvas->isDragging());
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 16.0);
        QCOMPARE(list->selectionModel()->selectedRows().size(), 1);
        release(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
    }

    void rejectsDegenerateVertexMoveAndContinuesDragging() {
        MainWindow window;
        const Polygon triangle({{0, 0}, {4, 0}, {0, 4}}, "Triangle");
        polygonModel(window)->addPolygon(triangle);
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        press(*canvas, canvas->toCanvas({0, 4}));
        move(*canvas, canvas->toCanvas({2, 0}));
        QVERIFY(canvas->isDragging());
        QVERIFY(polygonModel(window)->polygonAt(0).points() == triangle.points());
        const QPointF valid = canvas->toCanvas({1, 3});
        move(*canvas, valid);
        QVERIFY(near(polygonModel(window)->polygonAt(0).points()[2], {1, 3}));
        release(*canvas, valid);
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 6.0) < 1e-8);
    }

    void rejectsOutOfRangeMovesAndDraftPoints() {
        MainWindow window;
        const Polygon large({{-1e9, -1e9}, {1e9, -1e9}, {1e9, 1e9}, {-1e9, 1e9}}, "Large");
        polygonModel(window)->addPolygon(large);
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        press(*canvas, canvas->toCanvas({1e9, 1e9}));
        const QPointF target = canvas->toCanvas({1.01e9, 1e9});
        move(*canvas, target);
        release(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == large.points());
        chooseCreation(window, "drawPolygonAction");
        click(*canvas, {1.01e9, 0});
        QCOMPARE(canvas->draftPointCount(), 0);
        click(*canvas, {0, 0});
        QCOMPARE(canvas->draftPointCount(), 1);
        canvas->cancelInteraction();
    }

    void onlyVisibleShapesAreEditableAndTopShapeWins() {
        MainWindow window;
        polygonModel(window)->addPolygon(square);
        polygonModel(window)->addPolygon(Polygon(square.points(), "Top"));
        showWidget(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        QPointF target = canvas->toCanvas({3, 2});
        press(*canvas, canvas->toCanvas({2, 2}));
        move(*canvas, target);
        release(*canvas, target);
        QVERIFY(polygonModel(window)->polygonAt(0).points() == square.points());
        QVERIFY(near(polygonModel(window)->polygonAt(1).points()[0], {1, 0}));

        auto* list = window.findChild<QListView*>("polygonList");
        list->selectionModel()->select(polygonModel(window)->index(0),
                                       QItemSelectionModel::ClearAndSelect);
        const auto hiddenPoints = polygonModel(window)->polygonAt(1).points();
        target = canvas->toCanvas({3, 2});
        press(*canvas, canvas->toCanvas({2, 2}));
        move(*canvas, target);
        release(*canvas, target);
        QVERIFY(near(polygonModel(window)->polygonAt(0).points()[0], {1, 0}));
        QVERIFY(polygonModel(window)->polygonAt(1).points() == hiddenPoints);
    }

    void addingToSubsetShowsNewPolygon() {
        MainWindow window;
        polygonModel(window)->addPolygon(square);
        showWidget(window);
        auto* list = window.findChild<QListView*>("polygonList");
        list->selectionModel()->select(polygonModel(window)->index(0),
                                       QItemSelectionModel::ClearAndSelect);
        chooseCreation(window, "drawPolygonAction");
        auto* canvas = window.findChild<PolygonCanvas*>();
        click(*canvas, {1, 1});
        click(*canvas, {3, 1});
        click(*canvas, {1, 3});
        QTest::keyClick(canvas, Qt::Key_Return);
        QCOMPARE(polygonModel(window)->rowCount(), 2);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 2.0) < 1e-8);
    }
};

int main(int argc, char* argv[]) {
    return polygons::tests::runTests<InteractionTests>(argc, argv);
}

#include "interaction_tests.moc"
