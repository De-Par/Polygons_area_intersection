#include "ui/main_window.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_list_model.hpp"
#include "ui/theme.hpp"

#include <QApplication>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QTest>
#include <QTimer>

#include <cmath>

using namespace polygons;
using namespace polygons::ui;

namespace {

void clickRow(QListView& list, int row, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QModelIndex index = list.model()->index(row, 0);
    list.scrollTo(index);
    QTest::mouseClick(list.viewport(), Qt::LeftButton, modifiers, list.visualRect(index).center());
}

void show(MainWindow& window) {
    window.show();
    QApplication::processEvents();
}

} // namespace

class WorkflowTests final : public QObject {
    Q_OBJECT

  private slots:
    void repeatedClickRestoresWholeSceneAndArea() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        show(window);
        auto* list = window.findChild<QListView*>("polygonList");
        auto* area = window.findChild<QLabel*>("areaValue");
        auto* canvas = window.findChild<PolygonCanvas*>();
        const QPointF allView = canvas->toCanvas({0, 0});
        clickRow(*list, 0);
        QCOMPARE(list->selectionModel()->selectedRows().size(), 1);
        QCOMPARE(list->currentIndex(), list->model()->index(0, 0));
        QCOMPARE(area->text().toDouble(), 128.0);
        QVERIFY(window.findChild<QPushButton*>("editButton")->isEnabled());
        clickRow(*list, 0);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QVERIFY(!list->currentIndex().isValid());
        QVERIFY(std::abs(area->text().toDouble() - 128.0 / 3.0) < 1e-8);
        QCOMPARE(canvas->toCanvas({0, 0}), allView);
        QVERIFY(!window.findChild<QPushButton*>("editButton")->isEnabled());
        QVERIFY(!window.findChild<QPushButton*>("removeButton")->isEnabled());
        clickRow(*list, 1);
        QCOMPARE(list->selectionModel()->selectedRows(),
                 QModelIndexList{list->model()->index(1, 0)});
    }

    void groupModifiersWorkAndPlainRepeatClearsGroup() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        show(window);
        auto* list = window.findChild<QListView*>("polygonList");
        clickRow(*list, 0);
        clickRow(*list, 1, Qt::ControlModifier);
        QCOMPARE(list->selectionModel()->selectedRows().size(), 2);
        QVERIFY(!window.findChild<QPushButton*>("editButton")->isEnabled());
        clickRow(*list, 0);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QVERIFY(!list->currentIndex().isValid());
        clickRow(*list, 0);
        clickRow(*list, 2, Qt::ShiftModifier);
        QCOMPARE(list->selectionModel()->selectedRows().size(), 3);
        clickRow(*list, 1, Qt::ControlModifier);
        QCOMPARE(list->selectionModel()->selectedRows().size(), 2);
        QVERIFY(!list->selectionModel()->isSelected(list->model()->index(1, 0)));
        clickRow(*list, 2);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
    }

    void emptySpaceAlsoClearsFocus() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        show(window);
        auto* list = window.findChild<QListView*>("polygonList");
        clickRow(*list, 0);
        const QPoint blank(list->viewport()->width() / 2, list->viewport()->height() - 5);
        QVERIFY(!list->indexAt(blank).isValid());
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, blank);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QVERIFY(!list->currentIndex().isValid());
        QVERIFY(std::abs(window.findChild<QLabel*>("areaValue")->text().toDouble() - 128.0 / 3.0) <
                1e-8);
    }

    void doubleClickTogglesSelectionWithoutOpeningEditor() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        show(window);
        auto* list = window.findChild<QListView*>("polygonList");
        clickRow(*list, 0);
        const QPoint position = list->visualRect(list->model()->index(0, 0)).center();
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, position);
        QTest::mouseRelease(list->viewport(), Qt::LeftButton, Qt::NoModifier, position);
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QVERIFY(!window.findChild<PolygonDialog*>());
    }

    void dismissingCreationMenuKeepsSessionAndFocus() {
        MainWindow window;
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        show(window);
        auto* list = window.findChild<QListView*>("polygonList");
        clickRow(*list, 0);
        auto* button = window.findChild<QPushButton*>("addButton");
        bool menuSeen = false;
        QTimer::singleShot(0, &window, [&] {
            auto* menu = button->menu();
            QVERIFY(menu);
            QVERIFY(menu->isVisible());
            menuSeen = true;
            const QString screenshot = qEnvironmentVariable("POLYGONS_MENU_SCREENSHOT_PATH");
            if (!screenshot.isEmpty()) {
                QVERIFY(menu->grab().save(screenshot));
            }
            QTest::keyClick(menu, Qt::Key_Escape);
        });
        QTest::mouseClick(button, Qt::LeftButton);
        QTRY_VERIFY(menuSeen);
        QCOMPARE(list->model()->rowCount(), 4);
        QCOMPARE(list->selectionModel()->selectedRows(),
                 QModelIndexList{list->model()->index(0, 0)});
        QVERIFY(!window.findChild<PolygonCanvas*>()->isDrawing());
        QVERIFY(!window.findChild<PolygonDialog*>());
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 128.0);
    }
};

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    QApplication::setStyle("Fusion");
    applyTheme(application);
    WorkflowTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "workflow_tests.moc"
