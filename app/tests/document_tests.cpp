#include "io/polygon_document.hpp"
#include "polygons/geometry.hpp"
#include "test_support.hpp"
#include "ui/main_window.hpp"
#include "ui/polygon_list_model.hpp"

#include <QAbstractItemModelTester>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <cmath>

using namespace polygons;
using namespace polygons::io;
using namespace polygons::ui;
using polygons::tests::polygonModel;

namespace {

const QByteArray triangle = R"({"points":[[0,0],[4,0],[0,4]]})";

QByteArray document(const QByteArray& entry) {
    return R"({"format":"polygons","version":1,"polygons":[)" + entry + "]}";
}

QString rejection(const QByteArray& json) {
    try {
        (void)parsePolygonDocument(json);
    } catch (const DocumentError& error) {
        return QString::fromUtf8(error.what());
    }
    return {};
}

bool save(const QString& filename, const QByteArray& content) {
    QFile file(filename);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

} // namespace

class DocumentTests final : public QObject {
    Q_OBJECT

  private slots:
    void preservesNamesSourceOrderAndNumericPrecision() {
        const auto polygons = parsePolygonDocument(document(
            R"({"name":"  Sample Δ  ","points":[[4,0],[0,0],[0,4],[1.2345678901234567,1],[0,0]]})"));
        QCOMPARE(polygons.size(), std::size_t(1));
        QCOMPARE(QString::fromStdString(polygons[0].name()), QString::fromUtf8("Sample Δ"));
        const std::vector<Point> expected{{4, 0}, {0, 0}, {0, 4}, {1.2345678901234567, 1}, {0, 0}};
        QVERIFY(polygons[0].points() == expected);
        QCOMPARE(parsePolygonDocument(document(triangle))[0].name(), std::string("Polygon 1"));
        const auto limits =
            parsePolygonDocument(document(R"({"points":[[-1e9,-1e9],[1e9,-1e9],[-1e9,1e9]]})"));
        QCOMPARE(limits[0].points()[0].x, -1e9);
        QCOMPARE(limits[0].points()[1].x, 1e9);
    }

    void rejectsInvalidDocuments_data() {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<QString>("field");
        QTest::newRow("syntax") << QByteArray("{broken") << QString("JSON at byte");
        QTest::newRow("root-array") << QByteArray("[]") << QString("$");
        QTest::newRow("missing-format")
            << QByteArray(R"({"version":1,"polygons":[]})") << QString("$.format");
        QTest::newRow("wrong-format")
            << QByteArray(R"({"format":"geojson","version":1,"polygons":[]})")
            << QString("$.format");
        QTest::newRow("format-type")
            << QByteArray(R"({"format":1,"version":1,"polygons":[]})") << QString("$.format");
        QTest::newRow("missing-version")
            << QByteArray(R"({"format":"polygons","polygons":[]})") << QString("$.version");
        QTest::newRow("string-version")
            << QByteArray(R"({"format":"polygons","version":"1","polygons":[]})")
            << QString("$.version");
        QTest::newRow("null-version")
            << QByteArray(R"({"format":"polygons","version":null,"polygons":[]})")
            << QString("$.version");
        QTest::newRow("version") << QByteArray(R"({"format":"polygons","version":2,"polygons":[]})")
                                 << QString("$.version");
        QTest::newRow("fractional-version")
            << QByteArray(R"({"format":"polygons","version":1.1,"polygons":[]})")
            << QString("$.version");
        QTest::newRow("boolean-version")
            << QByteArray(R"({"format":"polygons","version":true,"polygons":[]})")
            << QString("$.version");
        QTest::newRow("root-typo")
            << QByteArray(R"({"format":"polygons","version":1,"polygons":[],"vertex":0})")
            << QString("$.vertex");
        QTest::newRow("empty") << document({}) << QString("$.polygons");
        QTest::newRow("not-array")
            << QByteArray(R"({"format":"polygons","version":1,"polygons":null})")
            << QString("$.polygons");
        QTest::newRow("missing-polygons")
            << QByteArray(R"({"format":"polygons","version":1})") << QString("$.polygons");
        QTest::newRow("not-object") << document("null") << QString("$.polygons[0]");
        QTest::newRow("entry-typo")
            << document(R"({"vertices":[]})") << QString("$.polygons[0].vertices");
        QTest::newRow("missing-points")
            << document(R"({"name":"test"})") << QString("$.polygons[0].points");
        QTest::newRow("points-type")
            << document(R"({"points":{}})") << QString("$.polygons[0].points");
        QTest::newRow("empty-points")
            << document(R"({"points":[]})") << QString("$.polygons[0].points");
        QTest::newRow("two-points")
            << document(R"({"points":[[0,0],[4,0]]})") << QString("$.polygons[0].points");
        QTest::newRow("point-object")
            << document(R"({"points":[{"x":0,"y":0}]})") << QString("$.polygons[0].points[0]");
        for (const QByteArray& value : {QByteArray("null"), QByteArray("0"), QByteArray("true"),
                                        QByteArray("\"point\""), QByteArray("[]")}) {
            QTest::newRow(qPrintable("point-" + QString::fromUtf8(value)))
                << document("{\"points\":[" + value + "]}") << QString("$.polygons[0].points[0]");
        }
        QTest::newRow("short-pair")
            << document(R"({"points":[[0]]})") << QString("$.polygons[0].points[0]");
        QTest::newRow("long-pair")
            << document(R"({"points":[[0,0,0]]})") << QString("$.polygons[0].points[0]");
        QTest::newRow("number-string") << document(R"({"points":[["0",0],[4,0],[0,4]]})")
                                       << QString("$.polygons[0].points[0][0]");
        QTest::newRow("number-bool") << document(R"({"points":[[0,false],[4,0],[0,4]]})")
                                     << QString("$.polygons[0].points[0][1]");
        QTest::newRow("number-null") << document(R"({"points":[[null,0],[4,0],[0,4]]})")
                                     << QString("$.polygons[0].points[0][0]");
        QTest::newRow("number-object") << document(R"({"points":[[0,{}],[4,0],[0,4]]})")
                                       << QString("$.polygons[0].points[0][1]");
        QTest::newRow("number-array") << document(R"({"points":[[[],0],[4,0],[0,4]]})")
                                      << QString("$.polygons[0].points[0][0]");
        QTest::newRow("range") << document(R"({"points":[[1000000001,0],[4,0],[0,4]]})")
                               << QString("$.polygons[0].points[0][0]");
        QTest::newRow("negative-range") << document(R"({"points":[[0,-1000000001],[4,0],[0,4]]})")
                                        << QString("$.polygons[0].points[0][1]");
        QTest::newRow("degenerate")
            << document(R"({"points":[[0,0],[1,1],[2,2]]})") << QString("$.polygons[0].points");
        QTest::newRow("duplicates")
            << document(R"({"points":[[0,0],[0,0],[4,4]]})") << QString("$.polygons[0].points");
        QTest::newRow("name-type") << document(R"({"name":0,"points":[[0,0],[4,0],[0,4]]})")
                                   << QString("$.polygons[0].name");
        QTest::newRow("blank-name") << document(R"({"name":"  ","points":[[0,0],[4,0],[0,4]]})")
                                    << QString("$.polygons[0].name");
        QTest::newRow("name-control") << document(R"({"name":"a\nb","points":[[0,0],[4,0],[0,4]]})")
                                      << QString("$.polygons[0].name");
        for (const int code : {0, 9, 13, 31, 127, 0x2028, 0x2029}) {
            QJsonObject entry = QJsonDocument::fromJson(triangle).object();
            entry["name"] = QString("a") + QChar(static_cast<ushort>(code)) + "b";
            QTest::newRow(qPrintable(QString("name-control-%1").arg(code)))
                << document(QJsonDocument(entry).toJson(QJsonDocument::Compact))
                << QString("$.polygons[0].name");
        }
        QTest::newRow("late-error") << document(triangle + R"(,{"points":[[0,0],[0,0],[0,0]]})")
                                    << QString("$.polygons[1].points");
    }

    void rejectsInvalidDocuments() {
        QFETCH(QByteArray, json);
        QFETCH(QString, field);
        const QString error = rejection(json);
        QVERIFY2(error.startsWith(field), qPrintable(error));
    }

    void enforcesDocumentLimits() {
        QVERIFY(rejection(QByteArray(kMaxDocumentBytes + 1, ' ')).contains("4 MiB"));
        QJsonObject root = QJsonDocument::fromJson(document(triangle)).object();
        const QJsonObject entry = root["polygons"].toArray()[0].toObject();
        QJsonArray polygons;
        for (int i = 0; i < kMaxDocumentPolygons; ++i) {
            polygons.append(entry);
        }
        root["polygons"] = polygons;
        QCOMPARE(parsePolygonDocument(QJsonDocument(root).toJson()).size(), std::size_t(256));
        polygons.append(entry);
        root["polygons"] = polygons;
        QVERIFY(rejection(QJsonDocument(root).toJson()).contains("256"));

        QJsonArray points = entry["points"].toArray();
        while (points.size() < kMaxDocumentPoints) {
            points.append(points[0]);
        }
        QJsonObject manyPoints = entry;
        manyPoints["points"] = points;
        root["polygons"] = QJsonArray{manyPoints};
        QCOMPARE(parsePolygonDocument(QJsonDocument(root).toJson())[0].points().size(),
                 std::size_t(10000));
        root["polygons"] = QJsonArray{manyPoints, entry};
        QVERIFY(rejection(QJsonDocument(root).toJson()).contains("10000"));
        manyPoints["name"] = QString(81, 'a');
        root["polygons"] = QJsonArray{manyPoints};
        QVERIFY(rejection(QJsonDocument(root).toJson()).contains(".name"));
    }

    void sampleFileUsesDocumentLoader() {
        const auto polygons = readPolygonDocument(POLYGONS_SAMPLE_FILE);
        QCOMPARE(polygons.size(), std::size_t(4));
        QCOMPARE(polygons[0].name(), std::string("Triangle 1"));
        const std::vector<Point> points{{16, 0}, {0, 0}, {8, 16}};
        QVERIFY(polygons[0].points() == points);
        QVERIFY(std::abs(intersectPolygons(polygons).area() - 128.0 / 3.0) < 1e-8);
    }

    void acceptsTrimmedNameLimitAndNumbersPolygonsInOrder() {
        QJsonObject entry = QJsonDocument::fromJson(triangle).object();
        const QString name(80, QChar(0x0416));
        entry["name"] = "  " + name + "  ";
        const auto polygons = parsePolygonDocument(document(
            triangle + ',' + QJsonDocument(entry).toJson(QJsonDocument::Compact) + ',' + triangle));
        QCOMPARE(polygons.size(), std::size_t(3));
        QCOMPARE(polygons[0].name(), std::string("Polygon 1"));
        QCOMPARE(QString::fromStdString(polygons[1].name()), name);
        QCOMPARE(polygons[2].name(), std::string("Polygon 3"));
    }

    void fileAndParserEnforceTheSameByteLimit() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString filename = directory.filePath("boundary.json");
        QByteArray json = document(triangle);
        json.append(QByteArray(kMaxDocumentBytes - json.size(), ' '));
        QVERIFY(save(filename, json));
        QCOMPARE(readPolygonDocument(filename).size(), std::size_t(1));
        QCOMPARE(parsePolygonDocument(json).size(), std::size_t(1));
        json.append(' ');
        QVERIFY(save(filename, json));
        QVERIFY(rejection(json).contains("4 MiB"));
        try {
            (void)readPolygonDocument(filename);
            QFAIL("An oversized file must be rejected before parsing");
        } catch (const DocumentError& error) {
            QVERIFY(QString::fromUtf8(error.what()).contains("4 MiB"));
        }
    }

    void appendsValidatedFileAsOneModelChange() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString filename = directory.filePath("shapes.json");
        QVERIFY(save(
            filename,
            document(
                R"({"name":"First","points":[[1,1],[3,1],[1,3]]},{"name":"Second","points":[[1,1],[2,1],[1,2]]})")));
        MainWindow window;
        auto* stored = polygonModel(window);
        QAbstractItemModelTester tester(stored,
                                        QAbstractItemModelTester::FailureReportingMode::QtTest);
        stored->addPolygon(Polygon({{0, 0}, {4, 0}, {4, 4}, {0, 4}}, "Existing"));
        auto* list = window.findChild<QListView*>("polygonList");
        list->selectionModel()->select(stored->index(0), QItemSelectionModel::Select);
        QSignalSpy inserted(stored, &QAbstractItemModel::rowsInserted);
        QVERIFY(window.importFile(filename));
        QCOMPARE(stored->rowCount(), 3);
        QCOMPARE(inserted.count(), 1);
        QCOMPARE(inserted[0][1].toInt(), 1);
        QCOMPARE(inserted[0][2].toInt(), 2);
        QCOMPARE(stored->polygonAt(0).name(), std::string("Existing"));
        QCOMPARE(stored->polygonAt(2).name(), std::string("Second"));
        QVERIFY(list->selectionModel()->selectedRows().isEmpty());
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 0.5);
        stored->addPolygons({});
        QCOMPARE(inserted.count(), 1);
    }

    void failedImportKeepsSessionAndSelection() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString filename = directory.filePath("invalid.json");
        QVERIFY(save(filename, document(triangle + R"(,{"points":[[0,0],[0,0],[0,0]]})")));
        MainWindow window;
        auto* stored = polygonModel(window);
        stored->addPolygon(Polygon({{0, 0}, {4, 0}, {0, 4}}, "Existing"));
        auto* list = window.findChild<QListView*>("polygonList");
        list->selectionModel()->select(stored->index(0), QItemSelectionModel::Select);
        QSignalSpy inserted(stored, &QAbstractItemModel::rowsInserted);
        bool errorSeen = false;
        QTimer::singleShot(0, &window, [&] {
            auto* message = window.findChild<QMessageBox*>();
            QVERIFY(message);
            errorSeen = true;
            QVERIFY(message->text().contains("invalid.json"));
            QVERIFY(message->informativeText().contains("$.polygons[1].points"));
            message->accept();
        });
        QVERIFY(!window.importFile(filename));
        QVERIFY(errorSeen);
        QCOMPARE(inserted.count(), 0);
        QCOMPARE(stored->rowCount(), 1);
        QCOMPARE(stored->polygonAt(0).name(), std::string("Existing"));
        QCOMPARE(list->selectionModel()->selectedRows().size(), 1);
        QCOMPARE(window.findChild<QLabel*>("areaValue")->text().toDouble(), 8.0);
        bool missingReported = false;
        try {
            (void)readPolygonDocument(directory.filePath("missing.json"));
        } catch (const DocumentError&) {
            missingReported = true;
        }
        QVERIFY(missingReported);
    }

    void importButtonOpensFilePickerAndCancellationKeepsData() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString filename = directory.filePath("shapes.json");
        QVERIFY(save(filename, document(triangle)));
        MainWindow window;
        window.show();
        bool pickerSeen = false;
        QTimer::singleShot(0, &window, [&] {
            auto* picker = window.findChild<QFileDialog*>();
            QVERIFY(picker);
            pickerSeen = true;
            picker->selectFile(filename);
            static_cast<QDialog*>(picker)->accept();
        });
        window.findChild<QPushButton*>("importButton")->click();
        QVERIFY(pickerSeen);
        QCOMPARE(polygonModel(window)->rowCount(), 1);
        bool cancellationSeen = false;
        QTimer::singleShot(0, &window, [&] {
            auto* picker = window.findChild<QFileDialog*>();
            QVERIFY(picker);
            cancellationSeen = true;
            picker->reject();
        });
        window.findChild<QPushButton*>("importButton")->click();
        QVERIFY(cancellationSeen);
        QCOMPARE(polygonModel(window)->rowCount(), 1);
    }
};

int main(int argc, char* argv[]) {
    return polygons::tests::runTests<DocumentTests>(argc, argv);
}

#include "document_tests.moc"
