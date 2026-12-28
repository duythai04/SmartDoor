#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Smart Door");
    QApplication::setOrganizationName("SmartDoor");
    app.setStyle("Fusion");
    MainWindow window;
    window.show();
    return app.exec();
}
