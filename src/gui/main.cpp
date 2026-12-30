#include <QApplication>

#include "gui/mainwindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("System Resource Optimizer");
    MainWindow w;
    w.show();
    return app.exec();
}
