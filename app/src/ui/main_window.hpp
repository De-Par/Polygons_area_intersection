#pragma once

#include <QMainWindow>

class QCloseEvent;
class QLabel;
class QListView;
class QPushButton;

namespace polygons::ui {

class PolygonCanvas;
class PolygonListModel;

/// Connects the model, geometry and scene; Qt owns the child widgets
class MainWindow final : public QMainWindow {
    Q_OBJECT

  public:
    explicit MainWindow(QWidget* parent = nullptr);
    /// Append a valid file; on failure, report the error and keep the session
    bool importFile(const QString& filename);

  protected:
    void closeEvent(QCloseEvent* event) override;

  private:
    void drawPolygon();
    void addPolygonFromCoordinates();
    void chooseImportFile();
    void editPolygon();
    void removeSelectedPolygons();
    void refreshScene();

    PolygonListModel* model_;
    QListView* polygonList_;
    PolygonCanvas* canvas_;
    QPushButton* addButton_;
    QPushButton* editButton_;
    QPushButton* removeButton_;
    QPushButton* importButton_;
    QPushButton* fitButton_;
    QPushButton* finishButton_;
    QPushButton* cancelButton_;
    QLabel* plotHint_;
    QLabel* areaValue_;
    QLabel* countLabel_;
    QLabel* scopeLabel_;
};

} // namespace polygons::ui
