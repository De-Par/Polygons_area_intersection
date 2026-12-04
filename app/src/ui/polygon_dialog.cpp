#include "ui/polygon_dialog.hpp"
#include "polygons/geometry.hpp"
#include "ui/editor_limits.hpp"

#include <QDialogButtonBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

namespace polygons::ui {
namespace {

class CoordinateTable final : public QTableWidget {
  public:
    explicit CoordinateTable(QWidget* parent) : QTableWidget(0, 2, parent) {}

    void finishEditing() {
        // A closed editor can still exist until Qt processes deferred deletion.
        for (auto* editor : findChildren<QLineEdit*>("coordinateEditor")) {
            if (!editor->isHidden()) {
                commitData(editor);
                closeEditor(editor, QAbstractItemDelegate::NoHint);
            }
        }
    }
};

class CoordinateDelegate final : public QStyledItemDelegate {
  public:
    explicit CoordinateDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem&,
                          const QModelIndex&) const override {
        auto* editor = new QLineEdit(parent);
        editor->setObjectName("coordinateEditor");
        auto* validator = new QDoubleValidator(-kCoordinateLimit, kCoordinateLimit, 15, editor);
        // Parsing and editing share decimal-point syntax on every system locale.
        validator->setLocale(QLocale::c());
        validator->setNotation(QDoubleValidator::ScientificNotation);
        editor->setValidator(validator);
        return editor;
    }
};

} // namespace

PolygonDialog::PolygonDialog(const Polygon& polygon, QWidget* parent)
    : QDialog(parent), nameEdit_(new QLineEdit(this)), pointTable_(new CoordinateTable(this)),
      errorLabel_(new QLabel(this)), removeButton_(new QPushButton(tr("Remove points"), this)) {
    setWindowTitle(polygon.empty() ? tr("Add polygon") : tr("Edit polygon"));
    setMinimumSize(440, 430);
    resize(500, 540);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(16);
    auto* form = new QFormLayout;
    nameEdit_->setObjectName("nameEdit");
    nameEdit_->setPlaceholderText(tr("Polygon name"));
    nameEdit_->setMaxLength(80);
    nameEdit_->setText(QString::fromStdString(polygon.name()));
    form->addRow(tr("Name"), nameEdit_);
    layout->addLayout(form);

    auto* hint = new QLabel(tr("Enter at least three noncollinear points in any order.\n"
                               "Use a decimal point; scientific notation is supported."),
                            this);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    pointTable_->setObjectName("pointTable");
    pointTable_->setHorizontalHeaderLabels({"X", "Y"});
    pointTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    pointTable_->horizontalHeader()->setMinimumSectionSize(
        fontMetrics().horizontalAdvance("-1.2345678901234567") + 24);
    resize(std::max(500, pointTable_->horizontalHeader()->minimumSectionSize() * 2 + 96), 540);
    pointTable_->verticalHeader()->setDefaultSectionSize(std::max(38, fontMetrics().height() + 16));
    pointTable_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    pointTable_->setAlternatingRowColors(true);
    pointTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    pointTable_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    pointTable_->setItemDelegate(new CoordinateDelegate(pointTable_));
    pointTable_->setAccessibleName(tr("Polygon coordinates"));
    layout->addWidget(pointTable_, 1);

    auto* actions = new QHBoxLayout;
    auto* addButton = new QPushButton(tr("Add point"), this);
    addButton->setObjectName("addPointButton");
    addButton->setAutoDefault(false);
    removeButton_->setObjectName("removePointsButton");
    removeButton_->setAutoDefault(false);
    removeButton_->setEnabled(false);
    actions->addWidget(addButton);
    actions->addWidget(removeButton_);
    actions->addStretch();
    layout->addLayout(actions);

    errorLabel_->setObjectName("errorLabel");
    errorLabel_->setStyleSheet("color: #b44254;");
    errorLabel_->setWordWrap(true);
    errorLabel_->hide();
    layout->addWidget(errorLabel_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Save)->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &PolygonDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PolygonDialog::reject);
    connect(addButton, &QPushButton::clicked, this, [this] { addPoint(); });
    connect(removeButton_, &QPushButton::clicked, this, &PolygonDialog::removeSelectedPoints);
    connect(pointTable_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        removeButton_->setEnabled(!pointTable_->selectionModel()->selectedRows().isEmpty());
    });
    connect(pointTable_, &QTableWidget::itemChanged, errorLabel_, &QWidget::hide);

    if (polygon.empty()) {
        for (int i = 0; i < 3; ++i) {
            addPoint();
        }
    } else {
        for (const Point& point : polygon.points()) {
            addPoint(&point);
        }
    }
    nameEdit_->setFocus();
}

const Polygon& PolygonDialog::polygon() const noexcept {
    return result_;
}

void PolygonDialog::addPoint(const Point* point) {
    const int row = pointTable_->rowCount();
    pointTable_->insertRow(row);
    for (int column = 0; column < 2; ++column) {
        auto* item = new QTableWidgetItem;
        item->setTextAlignment(Qt::AlignCenter);
        if (point) {
            item->setText(QString::number(column == 0 ? point->x : point->y, 'g', 17));
            item->setToolTip(item->text());
        }
        pointTable_->setItem(row, column, item);
    }
    pointTable_->setCurrentCell(row, 0);
}

void PolygonDialog::removeSelectedPoints() {
    auto rows = pointTable_->selectionModel()->selectedRows();
    // selectedRows() avoids deleting a row twice when both coordinate cells are selected.
    std::sort(rows.begin(), rows.end(),
              [](const QModelIndex& a, const QModelIndex& b) { return a.row() > b.row(); });
    for (const QModelIndex& row : rows) {
        pointTable_->removeRow(row.row());
    }
}

void PolygonDialog::showError(const QString& message) {
    errorLabel_->setText(message);
    errorLabel_->show();
}

void PolygonDialog::accept() {
    // Saving via the default button need not trigger a focus-out event.
    static_cast<CoordinateTable*>(pointTable_)->finishEditing();
    std::vector<Point> points;
    points.reserve(static_cast<std::size_t>(pointTable_->rowCount()));
    for (int row = 0; row < pointTable_->rowCount(); ++row) {
        // Revalidate table data rather than relying on the delegate alone: items
        // can also be supplied programmatically or contain an incomplete edit.
        Point point;
        for (int column = 0; column < 2; ++column) {
            const QTableWidgetItem* item = pointTable_->item(row, column);
            bool valid = false;
            const double value = item ? QLocale::c().toDouble(item->text().trimmed(), &valid) : 0.0;
            if (!valid || !std::isfinite(value) || std::abs(value) > kCoordinateLimit) {
                showError(
                    tr("Row %1: enter a finite coordinate between −1e9 and 1e9.").arg(row + 1));
                pointTable_->setCurrentCell(row, column);
                return;
            }
            (column == 0 ? point.x : point.y) = value;
        }
        points.push_back(point);
    }
    if (convexHull(points).size() < 3) {
        showError(tr("Use at least three distinct points that do not lie on one line."));
        return;
    }
    QString name = nameEdit_->text().trimmed();
    if (name.isEmpty()) {
        name = tr("Polygon");
    }
    result_ = Polygon(std::move(points), name.toStdString());
    QDialog::accept();
}

} // namespace polygons::ui
