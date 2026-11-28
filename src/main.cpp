#include "app/Application.h"
#include "ui/MainWindow.h"

int main(int argc, char *argv[])
{
    Application app(argc, argv);

    MainWindow window(app.settings());
    window.show();

    app.openFilesFromCommandLine();

    return app.exec();
}
