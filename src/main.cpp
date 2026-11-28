#include "app/Application.h"
#include "app/SingleInstance.h"
#include "ui/MainWindow.h"

#include <QFile>
#include <QFileInfo>

static QStringList collectPdfArguments(const QStringList &args)
{
    QStringList files;
    for (const QString &arg : args) {
        if (QFileInfo(arg).suffix().compare(QStringLiteral("pdf"), Qt::CaseInsensitive) == 0
            || QFile::exists(arg))
            files.append(arg);
    }
    return files;
}

int main(int argc, char *argv[])
{
    Application app(argc, argv);

    const QStringList files = collectPdfArguments(app.arguments().mid(1));

    SingleInstance singleInstance;
    if (singleInstance.tryForwardToRunningInstance(files))
        return 0;
    singleInstance.startListening();

    MainWindow window(app.settings());
    window.show();

    if (!files.isEmpty())
        window.openFiles(files);

    QObject::connect(&app, &Application::filesRequested, &window, &MainWindow::openFiles);
    QObject::connect(&singleInstance, &SingleInstance::filesReceived,
                     &window, &MainWindow::openFiles);

    return app.exec();
}
