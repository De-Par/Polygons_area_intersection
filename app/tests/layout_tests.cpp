#include "test_support.hpp"
#include "ui/main_window.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_list_model.hpp"

#include <QApplication>
#include <QFontDatabase>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>

using namespace polygons;
using namespace polygons::ui;
using polygons::tests::chooseCreation;
using polygons::tests::polygonModel;
using polygons::tests::showWidget;

namespace {

void verifyText(QWidget& root) {
    // Check actual allocations after Qt has applied styles and laid out widgets
    for (auto* text : root.findChildren<QLabel*>()) {
        if (!text->isVisible() || text->text().isEmpty()) {
            continue;
        }
        const QRect available = text->contentsRect();
        const int flags =
            static_cast<int>(text->alignment()) | (text->wordWrap() ? Qt::TextWordWrap : 0);
        const QRect needed = text->fontMetrics().boundingRect(available, flags, text->text());
        const QString details = QString("%1 (%2): needs %3x%4 px, has %5x%6 px")
                                    .arg(text->objectName(), text->text())
                                    .arg(needed.width())
                                    .arg(needed.height())
                                    .arg(available.width())
                                    .arg(available.height());
        QVERIFY2(needed.height() <= available.height(), qPrintable(details));
        QVERIFY2(needed.width() <= available.width(), qPrintable(details));
    }
    for (auto* button : root.findChildren<QPushButton*>()) {
        if (button->isVisible()) {
            const int needed =
                button->fontMetrics().size(Qt::TextShowMnemonic, button->text()).width() + 24;
            QVERIFY2(needed <= button->width(),
                     qPrintable(QString("%1 (%2): needs %3 px, has %4 px")
                                    .arg(button->objectName(), button->text())
                                    .arg(needed)
                                    .arg(button->width())));
        }
    }
}

} // namespace

class LayoutTests final : public QObject {
    Q_OBJECT

  private slots:
    void initTestCase() {
        QVERIFY2(!QFontDatabase::families().isEmpty(),
                 "Qt found no fonts; set QT_QPA_FONTDIR when using the offscreen platform");
    }

    void mnemonicButtonsFit_data() {
        QTest::addColumn<QString>("text");
        QTest::newRow("shortcut") << QString("&Save document");
        QTest::newRow("literal-ampersand") << QString("Save && close");
        QTest::newRow("suffix-shortcut") << QString("Save document (&S)");
    }

    void mnemonicButtonsFit() {
        QFETCH(QString, text);
        QWidget widget;
        auto* button = new QPushButton(text, &widget);
        button->setObjectName("mnemonicButton");
        showWidget(widget);
        button->resize(button->sizeHint());
        verifyText(widget);
    }

    void allTextFits_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<double>("fontSize");
        QTest::addColumn<QString>("fontFamily");
        QTest::newRow("compact") << QSize(840, 640) << 10.0 << QString();
        QTest::newRow("default") << QSize(1120, 780) << 10.0 << QString();
        QTest::newRow("large-font") << QSize(1024, 768) << 14.0 << QString();
        QTest::newRow("wide") << QSize(1600, 900) << 10.0 << QString();
        QTest::newRow("arial") << QSize(840, 640) << 10.0 << QString("Arial");
        QTest::newRow("arial-large") << QSize(1024, 768) << 14.0 << QString("Arial");
        QTest::newRow("verdana") << QSize(840, 640) << 10.0 << QString("Verdana");
        QTest::newRow("verdana-large") << QSize(1024, 768) << 14.0 << QString("Verdana");
    }

    void allTextFits() {
        QFETCH(QSize, size);
        QFETCH(double, fontSize);
        QFETCH(QString, fontFamily);
        const QFont original = QApplication::font();
        QFont enlarged = original;
        enlarged.setPointSizeF(fontSize);
        if (!fontFamily.isEmpty()) {
            enlarged.setFamily(fontFamily);
        }
        QApplication::setFont(enlarged);
        MainWindow window;
        window.resize(size);
        QVERIFY(window.importFile(POLYGONS_SAMPLE_FILE));
        showWidget(window);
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
        auto* stored = polygonModel(window);
        const Polygon large({{-1e9, -1e9}, {1e9, -1e9}, {1e9, 1e9}, {-1e9, 1e9}},
                            std::string(80, 'W'));
        stored->addPolygon(large);
        showWidget(window);
        verifyText(window);
        QVERIFY(list->visualRect(stored->index(0)).height() > list->fontMetrics().height() * 3);
        const QString screenshot = qEnvironmentVariable("POLYGONS_LAYOUT_SCREENSHOT_PREFIX");
        if (!screenshot.isEmpty()) {
            QVERIFY(window.grab().save(screenshot + "-long-name.png"));
        }
        PolygonDialog dialog(Polygon({{-1.2345678901234567, 0}, {4, 0}, {0, 4}}, "Precision"));
        showWidget(dialog);
        verifyText(dialog);
        auto* table = dialog.findChild<QTableWidget*>("pointTable");
        QVERIFY(table->columnWidth(0) >=
                table->fontMetrics().horizontalAdvance(table->item(0, 0)->text()) + 16);
    }
};

int main(int argc, char* argv[]) {
    return polygons::tests::runTests<LayoutTests>(argc, argv);
}

#include "layout_tests.moc"
