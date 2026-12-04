#pragma once

#include <QApplication>
#include <QColor>
#include <QFile>
#include <QFontDatabase>

#include <algorithm>
#include <array>

namespace polygons::ui {

inline QColor polygonColor(std::size_t index) {
    // The same row-based palette is used by list markers and plotted outlines.
    static const std::array<QColor, 6> colors{QColor("#5366d8"), QColor("#d98532"),
                                              QColor("#8f5bb4"), QColor("#2995ae"),
                                              QColor("#c25878"), QColor("#728e35")};
    return colors[index % colors.size()];
}

inline QColor intersectionColor() {
    return QColor("#087b61");
}

inline void applyTheme(QApplication& application) {
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    const QStringList families = QFontDatabase::families();
    if (!families.contains(font.family())) {
        for (const QString& fallback : {QString("Segoe UI"), QString("Helvetica Neue"),
                                        QString("DejaVu Sans"), QString("Arial")}) {
            if (families.contains(fallback)) {
                font.setFamily(fallback);
                break;
            }
        }
    }
    font.setPointSizeF(std::max(10.0, font.pointSizeF()));
    application.setFont(font);
    QFile stylesheet(":/style.qss");
    if (stylesheet.open(QIODevice::ReadOnly)) {
        application.setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
    }
}

} // namespace polygons::ui
