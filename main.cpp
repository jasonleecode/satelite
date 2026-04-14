#include <QApplication>
#include <QMainWindow>
#include <QSurfaceFormat>
#include "earthwidget.h"

int main(int argc, char *argv[])
{
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);

    QMainWindow window;
    window.setWindowTitle("Earth Satellite Constellation Visualization");
    window.resize(1400, 900);

    EarthWidget *widget = new EarthWidget(&window);
    window.setCentralWidget(widget);
    window.show();

    return app.exec();
}
