#include "test_support.hpp"
#include "ui/main_window.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_list_model.hpp"
#include "ui/theme.hpp"

#include <QApplication>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>

using namespace polygons;
using namespace polygons::ui;
using polygons::tests::chooseCreation;

namespace {

void verifyText(QWidget& root) {
    // Check actual allocations after Qt has applied styles and laid out widgets.
    for (auto* text : root.findChildren<QLabel*>()) {
        if (!text->isVisible() || text->text().isEmpty()) {
            continue;
        }
        const QRect available = text->contentsRect();
        const int flags =
            static_cast<int>(text->alignment()) | (text->wordWrap() ? Qt::TextWordWrap : 0);
        const QRect needed = text->fontMetrics().boundingRect(available, flags, text->text());
        QVERIFY2(needed.height() <= available.height(), qPrintable(text->objectName() + " height"));
        QVERIFY2(needed.width() <= available.width(), qPrintable(text->objectName() + " width"));
    }
    for (auto* button : root.findChildren<QPushButton*>()) {
        if (button->isVisible()) {
            QVERIFY2(button->fontMetrics().horizontalAdvance(button->text()) + 24 <=
                         button->width(),
                     qPrintable(button->objectName()));
        }
    }
}

} // namespace

class LayoutTests final : public QObject {
    Q_OBJECT

  private slots:
    void allTextFits_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<double>("fontSize");
        QTest::newRow("compact") << QSize(840, 640) << 10.0;
        QTest::newRow("default") << QSize(1120, 780) << 10.0;
        QTest::newRow("large-font") << QSize(1024, 768) << 14.0;
        QTest::newRow("wide") << QSize(1600, 900) << 10.0;
    }

    void allTextFits() {
        QFETCH(QSize, size);
        QFETCH(double, fontSize);
        const QFont original = QApplication::font();
        QFont enlarged = original;
        enlarged.setPointSizeF(fontSize);
        QApplication::setFont(enlarged);
        MainWindow window;
        window.resize(size);
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        window.show();
        QApplication::processEvents();
        verifyText(window);
        chooseCreation(window, "drawPolygonAction");
        QApplication::processEvents();
        verifyText(window);
        auto* canvas = window.findChild<PolygonCanvas*>();
        QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier,
                          canvas->toCanvas({1, 1}).toPoint());
        QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier,
                          canvas->toCanvas({5, 1}).toPoint());
        QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier,
                          canvas->toCanvas({1, 5}).toPoint());
        QApplication::processEvents();
        verifyText(window);
        const QString screenshot = qEnvironmentVariable("POLYGONS_LAYOUT_SCREENSHOT_PREFIX");
        if (!screenshot.isEmpty()) {
            QVERIFY(window.grab().save(screenshot + "-" + QTest::currentDataTag() + ".png"));
        }
        QApplication::setFont(original);
    }

    void longNamesWrapAndExtremeNumbersRemainReadable() {
        MainWindow window;
        window.resize(840, 640);
        auto* list = window.findChild<QListView*>("polygonList");
        auto* stored = qobject_cast<PolygonListModel*>(list->model());
        const Polygon large({{-1e9, -1e9}, {1e9, -1e9}, {1e9, 1e9}, {-1e9, 1e9}},
                            std::string(80, 'W'));
        stored->addPolygon(large);
        window.show();
        QApplication::processEvents();
        verifyText(window);
        QVERIFY(list->visualRect(stored->index(0)).height() > list->fontMetrics().height() * 3);
        const QString screenshot = qEnvironmentVariable("POLYGONS_LAYOUT_SCREENSHOT_PREFIX");
        if (!screenshot.isEmpty()) {
            QVERIFY(window.grab().save(screenshot + "-long-name.png"));
        }
        PolygonDialog dialog(Polygon({{-1.2345678901234567, 0}, {4, 0}, {0, 4}}, "Precision"));
        dialog.show();
        QApplication::processEvents();
        verifyText(dialog);
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        QVERIFY(table->columnWidth(0) >=
                table->fontMetrics().horizontalAdvance(table->item(0, 0)->text()) + 16);
    }
};

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    QApplication::setStyle("Fusion");
    applyTheme(application);
    LayoutTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "layout_tests.moc"
