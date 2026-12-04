#include "ui/main_window.hpp"
#include "io/polygon_document.hpp"
#include "polygons/geometry.hpp"
#include "ui/polygon_canvas.hpp"
#include "ui/polygon_dialog.hpp"
#include "ui/polygon_item_delegate.hpp"
#include "ui/polygon_list_model.hpp"
#include "ui/polygon_list_view.hpp"
#include "ui/theme.hpp"

#include <QAction>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace polygons::ui {
namespace {

QLabel* label(const QString& text, const char* name, QWidget* parent) {
    auto* widget = new QLabel(text, parent);
    widget->setObjectName(name);
    widget->setTextFormat(Qt::PlainText);
    return widget;
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Polygons — Convex intersection"));
    setMinimumSize(840, 640);
    resize(1120, 780);

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(14);
    auto* heading = new QVBoxLayout;
    heading->setSpacing(5);
    heading->addWidget(label(tr("POLYGONS / GEOMETRY WORKBENCH"), "eyebrow", central));
    heading->addWidget(label(tr("Polygon intersection"), "title", central));
    auto* subtitle =
        label(tr("Create convex shapes and measure the area they share."), "subtitle", central);
    subtitle->setWordWrap(true);
    heading->addWidget(subtitle);
    layout->addLayout(heading);

    auto* splitter = new QSplitter(Qt::Horizontal, central);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(16);
    layout->addWidget(splitter, 1);

    auto* sidebar = new QFrame(splitter);
    sidebar->setObjectName("sidebar");
    sidebar->setMinimumWidth(260);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 16, 16, 16);
    sideLayout->setSpacing(10);
    auto* sideHeading = new QHBoxLayout;
    sideHeading->addWidget(label(tr("Polygons"), "sectionTitle", sidebar));
    sideHeading->addStretch();
    countLabel_ = label("0", "countLabel", sidebar);
    sideHeading->addWidget(countLabel_);
    sideLayout->addLayout(sideHeading);

    model_ = new PolygonListModel(this);
    polygonList_ = new PolygonListView(sidebar);
    polygonList_->setObjectName("polygonList");
    polygonList_->setModel(model_);
    polygonList_->setItemDelegate(new PolygonItemDelegate(polygonList_));
    polygonList_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    polygonList_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    polygonList_->setWordWrap(true);
    polygonList_->setTextElideMode(Qt::ElideNone);
    polygonList_->setResizeMode(QListView::Adjust);
    polygonList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    polygonList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    polygonList_->setMinimumHeight(90);
    polygonList_->setAccessibleName(tr("Polygons included in the calculation"));
    sideLayout->addWidget(polygonList_, 1);

    addButton_ = new QPushButton(tr("+  Add polygon"), sidebar);
    addButton_->setObjectName("addButton");
    addButton_->setShortcut(QKeySequence::New);
    addButton_->setToolTip(tr("Choose how to create a polygon (Ctrl+N / ⌘N)"));
    auto* creationMenu = new QMenu(addButton_);
    creationMenu->setObjectName("creationMenu");
    auto* drawAction = creationMenu->addAction(tr("Draw on canvas"));
    drawAction->setObjectName("drawPolygonAction");
    auto* coordinatesAction = creationMenu->addAction(tr("Enter coordinates…"));
    coordinatesAction->setObjectName("coordinatesPolygonAction");
    addButton_->setMenu(creationMenu);
    connect(creationMenu, &QMenu::aboutToShow, this,
            [this, creationMenu] { creationMenu->setMinimumWidth(addButton_->width()); });
    sideLayout->addWidget(addButton_);
    auto* rowActions = new QHBoxLayout;
    editButton_ = new QPushButton(tr("Coordinates…"), sidebar);
    editButton_->setObjectName("editButton");
    editButton_->setToolTip(tr("Edit the name and exact coordinates of one selected polygon"));
    removeButton_ = new QPushButton(tr("Remove"), sidebar);
    removeButton_->setObjectName("removeButton");
    rowActions->addWidget(editButton_);
    rowActions->addWidget(removeButton_);
    sideLayout->addLayout(rowActions);

    importButton_ = new QPushButton(tr("Import JSON…"), sidebar);
    importButton_->setObjectName("importButton");
    importButton_->setShortcut(QKeySequence::Open);
    importButton_->setToolTip(tr("Add polygons from a JSON file (Ctrl+O / ⌘O)"));
    sideLayout->addWidget(importButton_);
    sidebar->setMinimumWidth(std::max(260, sideLayout->minimumSize().width()));

    auto* plotPanel = new QFrame(splitter);
    plotPanel->setObjectName("plotPanel");
    auto* plotLayout = new QVBoxLayout(plotPanel);
    plotLayout->setContentsMargins(16, 16, 16, 12);
    plotLayout->setSpacing(10);
    auto* plotHeading = new QHBoxLayout;
    plotHeading->addWidget(label(tr("Coordinate plane"), "sectionTitle", plotPanel));
    plotHeading->addStretch();
    auto* legend = label(tr("●  Intersection"), "legend", plotPanel);
    legend->setStyleSheet("color: #087b61;");
    plotHeading->addWidget(legend);
    fitButton_ = new QPushButton(tr("Fit view"), plotPanel);
    fitButton_->setObjectName("fitButton");
    fitButton_->setToolTip(tr("Fit all visible polygons in the coordinate plane"));
    plotHeading->addWidget(fitButton_);
    plotLayout->addLayout(plotHeading);
    canvas_ = new PolygonCanvas(plotPanel);
    plotLayout->addWidget(canvas_, 1);
    auto* drawingBar = new QWidget(plotPanel);
    // Reserve the same height in both modes to keep mouse coordinates stable.
    drawingBar->setMinimumHeight(fontMetrics().lineSpacing() * 3 + 12);
    auto* drawingLayout = new QHBoxLayout(drawingBar);
    drawingLayout->setContentsMargins(0, 0, 0, 0);
    plotHint_ = label({}, "canvasHint", drawingBar);
    plotHint_->setWordWrap(true);
    drawingLayout->addWidget(plotHint_, 1);
    finishButton_ = new QPushButton(tr("Finish"), drawingBar);
    finishButton_->setObjectName("finishButton");
    cancelButton_ = new QPushButton(tr("Cancel"), drawingBar);
    cancelButton_->setObjectName("cancelDrawingButton");
    drawingLayout->addWidget(finishButton_);
    drawingLayout->addWidget(cancelButton_);
    plotLayout->addWidget(drawingBar);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({280, 760});

    auto* resultCard = new QFrame(central);
    resultCard->setObjectName("resultCard");
    auto* resultLayout = new QHBoxLayout(resultCard);
    resultLayout->setContentsMargins(22, 14, 22, 14);
    auto* resultDescription = new QVBoxLayout;
    resultDescription->addWidget(label(tr("Intersection area"), "sectionTitle", resultCard));
    scopeLabel_ = label(tr("Add a polygon to begin"), "scopeLabel", resultCard);
    scopeLabel_->setWordWrap(true);
    resultDescription->addWidget(scopeLabel_);
    resultLayout->addLayout(resultDescription, 1);
    areaValue_ = label(QString::fromUtf8("—"), "areaValue", resultCard);
    areaValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    resultLayout->addWidget(areaValue_);
    resultLayout->addWidget(label(tr("units²"), "hint", resultCard));
    layout->addWidget(resultCard);

    // Model and selection notifications drive the same update path, so displayed
    // area and geometry cannot drift apart after editing or deleting a row.
    connect(drawAction, &QAction::triggered, this, &MainWindow::drawPolygon);
    connect(coordinatesAction, &QAction::triggered, this, &MainWindow::addPolygonFromCoordinates);
    connect(editButton_, &QPushButton::clicked, this, &MainWindow::editPolygon);
    connect(removeButton_, &QPushButton::clicked, this, &MainWindow::removeSelectedPolygons);
    connect(importButton_, &QPushButton::clicked, this, &MainWindow::chooseImportFile);
    connect(polygonList_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &MainWindow::refreshScene);
    connect(model_, &QAbstractItemModel::rowsInserted, this, &MainWindow::refreshScene);
    connect(model_, &QAbstractItemModel::rowsRemoved, this, &MainWindow::refreshScene);
    connect(model_, &QAbstractItemModel::dataChanged, this, &MainWindow::refreshScene);
    connect(fitButton_, &QPushButton::clicked, canvas_, &PolygonCanvas::fitScene);
    connect(finishButton_, &QPushButton::clicked, canvas_, &PolygonCanvas::finishDrawing);
    connect(cancelButton_, &QPushButton::clicked, canvas_, &PolygonCanvas::cancelInteraction);
    connect(canvas_, &PolygonCanvas::drawingChanged, this, &MainWindow::refreshScene);
    connect(canvas_, &PolygonCanvas::draftChanged, this, [this](int count, bool canFinish) {
        finishButton_->setEnabled(canFinish);
        if (canvas_->isDrawing()) {
            const QString instruction = canFinish    ? tr("%1 points · Enter to finish")
                                        : count >= 3 ? tr("%1 points · add a point off the line")
                                                     : tr("%1/3 points · click to add");
            plotHint_->setText(instruction.arg(count) + tr("\nBackspace: undo · Escape: cancel"));
        }
    });
    connect(canvas_, &PolygonCanvas::polygonCreated, this, [this](Polygon polygon) {
        model_->addPolygon(
            Polygon(polygon.points(), tr("Polygon %1").arg(model_->rowCount() + 1).toStdString()));
        polygonList_->selectionModel()->clear();
    });
    connect(canvas_, &PolygonCanvas::polygonEdited, this, [this](int row, Polygon polygon) {
        if (row >= 0 && row < model_->rowCount()) {
            model_->replacePolygon(row, std::move(polygon));
        }
    });
    auto* escapeShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escapeShortcut, &QShortcut::activated, this, [this] {
        if (canvas_->isDrawing() || canvas_->isDragging()) {
            canvas_->cancelInteraction();
        } else {
            polygonList_->selectionModel()->clear();
        }
    });
    refreshScene();
}

void MainWindow::drawPolygon() {
    canvas_->beginDrawing(polygonColor(static_cast<std::size_t>(model_->rowCount())));
}

void MainWindow::addPolygonFromCoordinates() {
    canvas_->cancelInteraction();
    const Polygon initial({}, tr("Polygon %1").arg(model_->rowCount() + 1).toStdString());
    PolygonDialog dialog(initial, this);
    // Both creation paths commit complete values and reveal the new polygon.
    if (dialog.exec() == QDialog::Accepted) {
        model_->addPolygon(dialog.polygon());
        polygonList_->selectionModel()->clear();
    }
}

void MainWindow::chooseImportFile() {
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Import polygons"), {}, tr("Polygon JSON (*.json);;All files (*)"));
    if (!filename.isEmpty()) {
        importFile(filename);
    }
}

bool MainWindow::importFile(const QString& filename) {
    // Validate the entire document before touching the model or selection.
    try {
        auto polygons = io::readPolygonDocument(filename);
        canvas_->cancelInteraction();
        model_->addPolygons(std::move(polygons));
        polygonList_->selectionModel()->clear();
        return true;
    } catch (const io::DocumentError& error) {
        QMessageBox message(QMessageBox::Warning, tr("Could not import polygons"),
                            tr("%1 could not be loaded.").arg(QFileInfo(filename).fileName()),
                            QMessageBox::Ok, this);
        message.setTextFormat(Qt::PlainText);
        message.setInformativeText(QString::fromUtf8(error.what()));
        message.exec();
        return false;
    }
}

void MainWindow::editPolygon() {
    canvas_->cancelInteraction();
    const auto rows = polygonList_->selectionModel()->selectedRows();
    if (rows.size() != 1) {
        return;
    }
    const int row = rows.front().row();
    PolygonDialog dialog(model_->polygonAt(row), this);
    if (dialog.exec() == QDialog::Accepted) {
        model_->replacePolygon(row, dialog.polygon());
    }
}

void MainWindow::removeSelectedPolygons() {
    canvas_->cancelInteraction();
    auto rows = polygonList_->selectionModel()->selectedRows();
    // Descending order preserves the row numbers of items still awaiting deletion.
    std::sort(rows.begin(), rows.end(),
              [](const QModelIndex& a, const QModelIndex& b) { return a.row() > b.row(); });
    for (const QModelIndex& row : rows) {
        model_->removeRow(row.row());
    }
}

void MainWindow::refreshScene() {
    const auto selected = polygonList_->selectionModel()->selectedRows();
    const bool drawing = canvas_->isDrawing();
    polygonList_->setEnabled(!drawing);
    addButton_->setEnabled(!drawing);
    editButton_->setEnabled(!drawing && selected.size() == 1);
    removeButton_->setEnabled(!drawing && !selected.isEmpty());
    importButton_->setEnabled(!drawing);
    fitButton_->setEnabled(!drawing && model_->rowCount() > 0);
    finishButton_->setVisible(drawing);
    cancelButton_->setVisible(drawing);
    if (!drawing) {
        plotHint_->setText(tr("Drag vertices or shapes · Add polygon to create"));
    }
    countLabel_->setText(QString::number(model_->rowCount()));

    std::vector<Polygon> shapes;
    std::vector<PlotPolygon> plots;
    // Source points retain their indices for mouse editing; derived hulls are used
    // for rendering and clipping. An empty selection includes every model row.
    for (int row = 0; row < model_->rowCount(); ++row) {
        const bool included = selected.isEmpty() || std::any_of(selected.begin(), selected.end(),
                                                                [row](const QModelIndex& index) {
                                                                    return index.row() == row;
                                                                });
        if (included) {
            const Polygon& source = model_->polygonAt(row);
            Polygon hull(convexHull(source.points()), source.name());
            shapes.push_back(hull);
            plots.push_back(
                {std::move(hull), polygonColor(static_cast<std::size_t>(row)), row, source});
        }
    }
    Polygon intersection = intersectPolygons(shapes);
    areaValue_->setText(shapes.empty() ? QString::fromUtf8("—")
                                       : QString::number(intersection.area(), 'g', 12));
    areaValue_->setToolTip(shapes.empty() ? QString()
                                          : QString::number(intersection.area(), 'g', 17));
    if (shapes.empty()) {
        scopeLabel_->setText(tr("Add a polygon to begin"));
    } else {
        const QString scope =
            selected.isEmpty() ? tr("All %1 polygons") : tr("%1 selected polygons");
        scopeLabel_->setText(scope.arg(shapes.size()) + (intersection.empty()
                                                             ? tr(" · no shared area")
                                                             : tr(" · updated automatically")));
    }
    canvas_->setScene(std::move(plots), std::move(intersection));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (model_->rowCount() == 0 ||
        QMessageBox::question(
            this, tr("Close Polygons?"),
            tr("Polygons are stored for this session only. Discard them and close?"),
            QMessageBox::Discard | QMessageBox::Cancel,
            QMessageBox::Cancel) == QMessageBox::Discard) {
        event->accept();
    } else {
        event->ignore();
    }
}

} // namespace polygons::ui
