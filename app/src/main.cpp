#include "ui/main_window.hpp"
#include "ui/theme.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QLocale>

int main(int argc, char* argv[]) {
    // Keep the English interface and numeric conventions independent of the OS locale.
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QApplication application(argc, argv);
    QApplication::setApplicationName("Polygons");
    QApplication::setApplicationVersion(POLYGONS_APP_VERSION);
    QApplication::setOrganizationName("Polygons");
    QApplication::setWindowIcon(QIcon(":/icons/logo.ico"));
    QApplication::setStyle("Fusion");
    QApplication::setLayoutDirection(Qt::LeftToRight);
    polygons::ui::applyTheme(application);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        "Compute and visualize intersections of convex polygon hulls.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("file", "Import a polygon JSON document.", "[file]");
    parser.process(application);

    const QStringList files = parser.positionalArguments();
    if (files.size() > 1) {
        parser.showHelp(1);
    }
    polygons::ui::MainWindow window;
    if (!files.isEmpty() && !window.importFile(files.front())) {
        return 1;
    }
    window.show();
    return QApplication::exec();
}
