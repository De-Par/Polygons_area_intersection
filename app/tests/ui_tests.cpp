#include "polygons/geometry.hpp"
#include "test_support.hpp"
#include "ui/main_window.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_list_model.hpp"

#include <QAbstractItemModelTester>
#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QPersistentModelIndex>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTest>
#include <QTimer>

#include <cmath>
#include <stdexcept>

using namespace polygons;
using namespace polygons::ui;
using polygons::tests::chooseCreation;
using polygons::tests::polygonModel;

namespace {

void setPoints(PolygonDialog& dialog, const std::vector<Point>& points) {
    auto* table = dialog.findChild<QTableWidget*>("pointTable");
    table->setRowCount(static_cast<int>(points.size()));
    for (int row = 0; row < table->rowCount(); ++row) {
        const Point& point = points[static_cast<std::size_t>(row)];
        table->setItem(row, 0, new QTableWidgetItem(QString::number(point.x, 'g', 17)));
        table->setItem(row, 1, new QTableWidgetItem(QString::number(point.y, 'g', 17)));
    }
}

QRect outlineBounds(const QImage& image, const QColor& color) {
    QRect bounds;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            // Small color differences account for antialiasing at contour edges
            if (std::abs(pixel.red() - color.red()) <= 8 &&
                std::abs(pixel.green() - color.green()) <= 8 &&
                std::abs(pixel.blue() - color.blue()) <= 8) {
                const QRect sample(x, y, 1, 1);
                bounds = bounds.isNull() ? sample : bounds.united(sample);
            }
        }
    }
    return bounds;
}

template <typename Action> bool throwsOutOfRange(Action action) {
    // Keep exception checks compatible with the minimum supported Qt Test version
    try {
        action();
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

} // namespace

class UiTests final : public QObject {
    Q_OBJECT

  private slots:
    void modelMaintainsQtContract() {
        PolygonListModel model;
        QAbstractItemModelTester tester(&model,
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        const Polygon first({{0, 0}, {2, 0}, {0, 2}}, "first");
        model.addPolygon(first);
        model.addPolygon(Polygon(first.points(), "second"));
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.data(model.index(0)).toString().contains("first"));
        model.replacePolygon(1, Polygon(first.points(), "renamed"));
        QCOMPARE(model.polygonAt(1).name(), std::string("renamed"));
        QVERIFY(!model.removeRows(-1, 1));
        QVERIFY(!model.removeRows(0, 3));
        QVERIFY(model.removeRows(0, 1));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.polygonAt(0).name(), std::string("renamed"));
        QVERIFY(model.removeRows(0, 1));
        QCOMPARE(model.rowCount(), 0);
    }

    void modelSignalsAndInvalidIndexes() {
        PolygonListModel model;
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        const Polygon triangle({{0, 0}, {2, 0}, {0, 2}}, "triangle");
        model.addPolygon(triangle);
        model.addPolygon(triangle);
        QCOMPARE(inserted.count(), 2);
        QCOMPARE(inserted[1][1].toInt(), 1);
        QCOMPARE(inserted[1][2].toInt(), 1);
        QCOMPARE(model.rowCount(model.index(0)), 0);

        PolygonListModel foreign;
        foreign.addPolygon(triangle);
        QVERIFY(!model.data({}).isValid());
        QVERIFY(!model.data(foreign.index(0)).isValid());
        QVERIFY(!model.data(model.index(0), Qt::UserRole).isValid());
        QVERIFY(!model.removeRows(0, 0));
        QVERIFY(!model.removeRows(0, -1));
        QVERIFY(!model.removeRows(0, 1, model.index(0)));
        QCOMPARE(removed.count(), 0);
        QVERIFY(throwsOutOfRange([&] { (void)model.polygonAt(-1); }));
        QVERIFY(throwsOutOfRange([&] { model.replacePolygon(2, triangle); }));
        QCOMPARE(changed.count(), 0);

        model.replacePolygon(0, Polygon(triangle.points(), "renamed"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][0]), model.index(0));
        QCOMPARE(qvariant_cast<QModelIndex>(changed[0][1]), model.index(0));
        QVERIFY(model.removeRows(0, 1));
        QCOMPARE(removed.count(), 1);
        QCOMPARE(removed[0][1].toInt(), 0);
        QCOMPARE(removed[0][2].toInt(), 0);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(qvariant_cast<QList<int>>(changed[1][2]), QList<int>{Qt::DecorationRole});
    }

    void modelBatchNotificationsExposeConsistentStorage() {
        PolygonListModel model;
        QAbstractItemModelTester tester(&model,
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        QList<int> counts;
        connect(&model, &QAbstractItemModel::rowsAboutToBeInserted, &model,
                [&] { counts.append(model.rowCount()); });
        connect(&model, &QAbstractItemModel::rowsInserted, &model,
                [&] { counts.append(model.rowCount()); });
        connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved, &model,
                [&] { counts.append(model.rowCount()); });
        connect(&model, &QAbstractItemModel::rowsRemoved, &model,
                [&] { counts.append(model.rowCount()); });
        const Polygon triangle({{0, 0}, {2, 0}, {0, 2}}, "first");
        model.addPolygons(
            {triangle, Polygon(triangle.points(), "second"), Polygon(triangle.points(), "third")});
        QCOMPARE(model.polygonAt(0).name(), std::string("first"));
        QCOMPARE(model.polygonAt(2).name(), std::string("third"));
        model.addPolygons({});
        QVERIFY(model.removeRows(0, 2));
        QCOMPARE(model.polygonAt(0).name(), std::string("third"));
        QCOMPARE(counts, QList<int>({0, 3, 3, 1}));
    }

    void persistentIndexesFollowRowsAndSurviveReplacement() {
        PolygonListModel model;
        const Polygon triangle({{0, 0}, {2, 0}, {0, 2}}, "original");
        model.addPolygons({triangle, triangle, triangle});
        QPersistentModelIndex retained(model.index(2));
        QPersistentModelIndex removed(model.index(0));
        QVERIFY(model.removeRow(0));
        QVERIFY(!removed.isValid());
        QCOMPARE(retained.row(), 1);
        model.replacePolygon(1, Polygon(triangle.points(), "renamed"));
        QVERIFY(retained.isValid());
        QVERIFY(retained.data().toString().startsWith("renamed\n"));
        model.addPolygon(triangle);
        QCOMPARE(retained.row(), 1);
        QVERIFY(model.removeRows(0, model.rowCount()));
        QVERIFY(!retained.isValid());
    }

    void modelTooltipEscapesNamesAndReportsHullArea() {
        PolygonListModel model;
        model.addPolygon(
            Polygon({{0, 0}, {3, 0}, {3, 1}, {1, 1}, {1, 3}, {0, 3}}, "<b>Shape & \"name\"</b>"));
        const QModelIndex index = model.index(0);
        QCOMPARE(index.data().toString(), QString("<b>Shape & \"name\"</b>\n6 points"));
        QCOMPARE(index.data(Qt::ToolTipRole).toString(),
                 QString("<p>&lt;b&gt;Shape &amp; &quot;name&quot;&lt;/b&gt;</p>"
                         "<p>Convex hull area: 7</p>"));
    }

    void dialogRejectsMissingCellAndSelectsInvalidCoordinate() {
        PolygonDialog dialog;
        setPoints(dialog, {{0, 0}, {2, 0}, {0, 2}});
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        delete table->takeItem(1, 1);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QCOMPARE(table->currentRow(), 1);
        QCOMPARE(table->currentColumn(), 1);
        QVERIFY(dialog.findChild<QLabel*>("errorLabel")->text().startsWith("Row 2:"));
        table->setItem(1, 1, new QTableWidgetItem("0"));
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
    }

    void dialogAcceptsAndPreservesSourcePoints() {
        PolygonDialog dialog;
        const std::vector<Point> points{{0, 0}, {2, 0}, {0, 2}, {0.5, 0.5}};
        setPoints(dialog, points);
        dialog.findChild<QLineEdit*>("nameEdit")->setText("  Sample  ");
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(dialog.polygon().name(), std::string("Sample"));
        QVERIFY(dialog.polygon().points() == points);
        PolygonDialog editor(dialog.polygon());
        QCOMPARE(editor.findChild<QTableWidget*>("pointTable")->rowCount(), 4);
        editor.reject();
        QCOMPARE(editor.result(), int(QDialog::Rejected));
    }

    void dialogRejectsInvalidAndDegenerateInput() {
        PolygonDialog dialog;
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QVERIFY(!dialog.findChild<QLabel*>("errorLabel")->isHidden());
        setPoints(dialog, {{0, 0}, {1, 1}, {2, 2}});
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        setPoints(dialog, {{0, 0}, {0, 0}, {1, 1}});
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        setPoints(dialog, {{0, 0}, {1, 0}, {0, 1}});
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        for (const QString& bad : {QString("nan"), QString("inf"), QString("1e999"),
                                   QString("1e10"), QString("-"), QString("1,5")}) {
            table->item(0, 0)->setText(bad);
            dialog.accept();
            QCOMPARE(dialog.result(), int(QDialog::Rejected));
        }
        table->item(0, 0)->setText("1e-3");
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
    }

    void dialogCoordinateLimitsAndDefaultName() {
        const std::vector<Point> points{{-1e9, -1e9}, {1e9, -1e9}, {-1e9, 1e9}};
        PolygonDialog dialog;
        setPoints(dialog, points);
        dialog.findChild<QLineEdit*>("nameEdit")->setText("   ");
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(dialog.polygon().name(), std::string("Polygon"));
        QVERIFY(dialog.polygon().points() == points);

        PolygonDialog invalid;
        setPoints(invalid, points);
        invalid.findChild<QTableWidget*>("pointTable")->item(0, 0)->setText("-1000000001");
        invalid.accept();
        QCOMPARE(invalid.result(), int(QDialog::Rejected));
        QVERIFY(!invalid.findChild<QLabel*>("errorLabel")->isHidden());
    }

    void removesDistinctSelectedPointRows() {
        PolygonDialog dialog;
        setPoints(dialog, {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {2, 2}});
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        auto* selection = table->selectionModel();
        selection->clearSelection();
        auto* remove = dialog.findChild<QPushButton*>("removePointsButton");
        QVERIFY(!remove->isEnabled());
        selection->select(table->model()->index(1, 0),
                          QItemSelectionModel::Select | QItemSelectionModel::Rows);
        selection->select(table->model()->index(3, 0),
                          QItemSelectionModel::Select | QItemSelectionModel::Rows);
        QVERIFY(remove->isEnabled());
        remove->click();
        QCOMPARE(table->rowCount(), 3);
        QVERIFY(!remove->isEnabled());
        QCOMPARE(table->item(0, 0)->text(), QString("0"));
        QCOMPARE(table->item(1, 1)->text(), QString("1"));
        QCOMPARE(table->item(2, 0)->text(), QString("2"));
    }

    void commitsActiveCoordinateEditor() {
        PolygonDialog dialog;
        setPoints(dialog, {{0, 0}, {2, 0}, {0, 2}});
        dialog.show();
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        table->editItem(table->item(1, 0));
        auto* editor = table->findChild<QLineEdit*>();
        QVERIFY(editor);
        editor->setFocus();
        editor->setText("4");
        // Close one editor and open another before deferred deletion runs
        table->itemDelegate()->commitData(editor);
        table->itemDelegate()->closeEditor(editor, QAbstractItemDelegate::NoHint);
        QCOMPARE(table->item(1, 0)->text(), QString("4"));
        table->editItem(table->item(2, 1));
        QLineEdit* active = nullptr;
        for (auto* candidate : table->findChildren<QLineEdit*>("coordinateEditor")) {
            if (!candidate->isHidden()) {
                active = candidate;
            }
        }
        QVERIFY(active);
        active->setText("6");
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(dialog.polygon().points()[1].x, 4.0);
        QCOMPARE(dialog.polygon().points()[2].y, 6.0);
    }

    void sampleSelectionRemovalAndRendering() {
        MainWindow window;
        window.show();
        auto* area = window.findChild<QLabel*>("areaValue");
        auto* list = window.findChild<QListView*>("polygonList");
        auto* model = polygonModel(window);
        QVERIFY(!window.findChild<QPushButton*>("editButton")->isEnabled());
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        QCOMPARE(model->rowCount(), 4);
        QVERIFY(std::abs(area->text().toDouble() - 128.0 / 3.0) < 1e-8);
        QVERIFY(window.findChild<QPushButton*>("importButton")->isEnabled());
        QTest::qWait(30);
        QVERIFY(!window.grab().isNull());
        const QString screenshot = qEnvironmentVariable("POLYGONS_SCREENSHOT_PATH");
        if (!screenshot.isEmpty()) {
            QVERIFY(window.grab().save(screenshot));
        }

        auto* selection = list->selectionModel();
        selection->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        QCOMPARE(area->text().toDouble(), 128.0);
        QVERIFY(window.findChild<QPushButton*>("editButton")->isEnabled());
        selection->select(model->index(2), QItemSelectionModel::Select);
        QVERIFY(!window.findChild<QPushButton*>("editButton")->isEnabled());
        window.findChild<QPushButton*>("removeButton")->click();
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(model->polygonAt(0).name(), std::string("Triangle 2"));
        QCOMPARE(model->polygonAt(1).name(), std::string("Triangle 4"));
        selection->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier,
                          list->visualRect(model->index(0)).center());
        QVERIFY(selection->selectedRows().isEmpty());
        selection->select(model->index(0), QItemSelectionModel::Select);
        selection->select(model->index(1), QItemSelectionModel::Select);
        window.findChild<QPushButton*>("removeButton")->click();
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(area->text(), QString::fromUtf8("—"));
        QVERIFY(window.findChild<QPushButton*>("importButton")->isEnabled());
    }

    void editsThroughMainWindow() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        auto* list = window.findChild<QListView*>("polygonList");
        auto* model = polygonModel(window);
        list->selectionModel()->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        QTimer::singleShot(0, [&] {
            auto* dialog = window.findChild<PolygonDialog*>();
            QVERIFY(dialog);
            dialog->findChild<QLineEdit*>("nameEdit")->setText("Edited triangle");
            setPoints(*dialog, {{0, 0}, {4, 0}, {0, 4}});
            dialog->accept();
        });
        window.findChild<QPushButton*>("editButton")->click();
        QCOMPARE(model->polygonAt(0).name(), std::string("Edited triangle"));
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 8.0);
    }

    void cancelsCoordinateEditsThroughMainWindow() {
        MainWindow window;
        auto* list = window.findChild<QListView*>("polygonList");
        auto* model = polygonModel(window);
        model->addPolygon(Polygon({{0, 0}, {4, 0}, {0, 4}}, "Original"));
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 8.0);
        const auto original = model->polygonAt(0).points();
        list->selectionModel()->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        QTimer::singleShot(0, [&] {
            auto* dialog = window.findChild<PolygonDialog*>();
            QVERIFY(dialog);
            setPoints(*dialog, {{0, 0}, {8, 0}, {0, 8}});
            dialog->reject();
        });
        window.findChild<QPushButton*>("editButton")->click();
        QVERIFY(model->polygonAt(0).points() == original);
    }

    void createsThroughCoordinateTableAndShowsNewPolygon() {
        MainWindow window;
        window.show();
        auto* list = window.findChild<QListView*>("polygonList");
        auto* model = polygonModel(window);
        const Polygon original({{0, 0}, {4, 0}, {4, 4}, {0, 4}}, "Original");
        model->addPolygon(original);
        list->selectionModel()->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        const std::vector<Point> points{{1, 3}, {1, 1}, {3, 1}, {1.5, 1.5}};
        bool tableOpened = false;
        chooseCreation(window, "coordinatesPolygonAction", [&] {
            auto* dialog = window.findChild<PolygonDialog*>();
            QVERIFY(dialog);
            tableOpened = true;
            auto* name = dialog->findChild<QLineEdit*>("nameEdit");
            QCOMPARE(name->text(), QString("Polygon 2"));
            QCOMPARE(dialog->findChild<QTableWidget*>("pointTable")->rowCount(), 3);
            QCOMPARE(model->rowCount(), 1);
            setPoints(*dialog, {{0, 0}, {1, 1}, {2, 2}});
            dialog->accept();
            QCOMPARE(model->rowCount(), 1);
            QVERIFY(dialog->isVisible());
            setPoints(*dialog, points);
            name->setText("From table");
            dialog->accept();
        });
        QVERIFY(tableOpened);
        QCOMPARE(model->rowCount(), 2);
        QCOMPARE(model->polygonAt(1).name(), std::string("From table"));
        QVERIFY(model->polygonAt(1).points() == points);
        QVERIFY(model->polygonAt(0).points() == original.points());
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 2.0);
        QVERIFY(!window.findChild<PolygonCanvas*>()->isDrawing());

        // Table input remains editable through the same mouse interaction path
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF target = canvas->toCanvas({3.5, 1}).toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier,
                          canvas->toCanvas({3, 1}).toPoint());
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, target.toPoint());
        QVERIFY(model->polygonAt(1).points() != points);
        QCOMPARE(model->polygonAt(1).name(), std::string("From table"));
        QVERIFY(model->polygonAt(0).points() == original.points());
    }

    void cancelsCoordinateCreationWithoutChangingSession() {
        MainWindow window;
        window.show();
        auto* list = window.findChild<QListView*>("polygonList");
        auto* model = polygonModel(window);
        bool emptyTableOpened = false;
        chooseCreation(window, "coordinatesPolygonAction", [&] {
            auto* dialog = window.findChild<PolygonDialog*>();
            QVERIFY(dialog);
            emptyTableOpened = true;
            QCOMPARE(dialog->findChild<QLineEdit*>("nameEdit")->text(), QString("Polygon 1"));
            dialog->reject();
        });
        QVERIFY(emptyTableOpened);
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text(), QString::fromUtf8("—"));

        const Polygon original({{0, 0}, {4, 0}, {0, 4}}, "Original");
        model->addPolygon(original);
        list->selectionModel()->select(model->index(0), QItemSelectionModel::ClearAndSelect);
        bool populatedTableOpened = false;
        chooseCreation(window, "coordinatesPolygonAction", [&] {
            auto* dialog = window.findChild<PolygonDialog*>();
            QVERIFY(dialog);
            populatedTableOpened = true;
            setPoints(*dialog, {{0, 0}, {8, 0}, {0, 8}});
            dialog->reject();
        });
        QVERIFY(populatedTableOpened);
        QCOMPARE(model->rowCount(), 1);
        QVERIFY(model->polygonAt(0).points() == original.points());
        QCOMPARE(list->selectionModel()->selectedRows(), QModelIndexList{model->index(0)});
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 8.0);
    }

    void closeConfirmationPreservesOrDiscardsSession() {
        MainWindow empty;
        empty.show();
        QVERIFY(empty.close());

        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        window.show();
        bool cancelPromptSeen = false;
        bool cancelIsDefault = false;
        QTimer::singleShot(0, &window, [&] {
            if (auto* prompt = window.findChild<QMessageBox*>()) {
                cancelPromptSeen = true;
                cancelIsDefault = prompt->defaultButton() == prompt->button(QMessageBox::Cancel);
                prompt->button(QMessageBox::Cancel)->click();
            }
        });
        QVERIFY(!window.close());
        QVERIFY(cancelPromptSeen);
        QVERIFY(cancelIsDefault);
        QVERIFY(window.isVisible());
        QCOMPARE(window.findChild<QListView*>("polygonList")->model()->rowCount(), 4);

        bool discardPromptSeen = false;
        QTimer::singleShot(0, &window, [&] {
            if (auto* prompt = window.findChild<QMessageBox*>()) {
                discardPromptSeen = true;
                prompt->button(QMessageBox::Discard)->click();
            }
        });
        QVERIFY(window.close());
        QVERIFY(discardPromptSeen);
        QVERIFY(!window.isVisible());
    }

    void canvasPreservesProportionsAndClearsScene() {
        PolygonCanvas canvas;
        const QColor color = polygonColor(0);
        const Polygon square({{0, 0}, {4, 0}, {4, 4}, {0, 4}});
        canvas.setScene({{square, color}}, {});
        canvas.show();
        for (const QSize size : {QSize(600, 360), QSize(360, 600)}) {
            canvas.resize(size);
            const QRect outline = outlineBounds(canvas.grab().toImage(), color);
            QVERIFY(!outline.isNull());
            // A square must stay square in both landscape and portrait viewports
            QVERIFY(std::abs(outline.width() - outline.height()) <= 2);
        }
        canvas.setScene({}, {});
        QVERIFY(outlineBounds(canvas.grab().toImage(), color).isNull());
    }
};

int main(int argc, char* argv[]) {
    return polygons::tests::runTests<UiTests>(argc, argv);
}

#include "ui_tests.moc"
