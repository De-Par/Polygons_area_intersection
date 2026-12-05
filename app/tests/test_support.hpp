#pragma once

#include "ui/main_window.hpp"
#include "ui/polygon_list_model.hpp"
#include "ui/theme.hpp"

#include <QAction>
#include <QApplication>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QTest>
#include <QTimer>

#include <functional>

namespace polygons::tests {

inline ui::PolygonListModel* polygonModel(const ui::MainWindow& window) {
    return qobject_cast<ui::PolygonListModel*>(
        window.findChild<QListView*>("polygonList")->model());
}

inline void showWidget(QWidget& widget) {
    widget.show();
    QApplication::processEvents();
}

template <typename Test> int runTests(int argc, char* argv[]) {
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication application(argc, argv);
    // Keep modal tests running after a window closes
    application.setQuitOnLastWindowClosed(false);
    QApplication::setStyle("Fusion");
    ui::applyTheme(application);
    Test tests;
    return QTest::qExec(&tests, argc, argv);
}

inline void chooseCreation(ui::MainWindow& window, const char* actionName,
                           std::function<void()> onDialog = {}) {
    auto* button = window.findChild<QPushButton*>("addButton");
    QVERIFY(button);
    auto* menu = button->menu();
    QVERIFY(menu);
    auto* action = menu->findChild<QAction*>(actionName);
    QVERIFY(action);
    bool chosen = false;
    QTimer::singleShot(0, menu, [&, menu, action, onDialog] {
        QVERIFY(menu->isVisible());
        for (auto* item : menu->actions()) {
            QVERIFY(menu->fontMetrics().horizontalAdvance(item->text()) + 24 <=
                    menu->actionGeometry(item).width());
        }
        // The editor handler must run after the menu choice opens the modal dialog
        if (onDialog) {
            QTimer::singleShot(0, &window, onDialog);
        }
        menu->setActiveAction(action);
        QTest::keyClick(menu, Qt::Key_Return);
        chosen = true;
    });
    button->click();
    QTRY_VERIFY(chosen);
}

} // namespace polygons::tests
