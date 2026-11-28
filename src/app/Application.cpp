#include "app/Application.h"

#include "settings/Settings.h"
#include "ui/MainWindow.h"

#include <QEvent>
#include <QFileOpenEvent>
#include <QFile>
#include <QFileInfo>
#include <QStyleFactory>

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
    setOrganizationName(QStringLiteral("AcrobatX"));
    setApplicationName(QStringLiteral("PDFStudio"));
    setApplicationVersion(QStringLiteral("1.0.0"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/app/acrobatx.ico")));

    m_settings = std::make_shared<Settings>(nullptr);
    applyTheme();
}

Application::~Application() = default;

void Application::applyTheme()
{
    QString styleSheet;
    if (m_settings->theme() == Settings::Theme::Light) {
        QFile f(QStringLiteral(":/styles/light.qss"));
        if (f.open(QFile::ReadOnly | QFile::Text))
            styleSheet = QString::fromUtf8(f.readAll());
    } else if (m_settings->theme() == Settings::Theme::Dark) {
        QFile f(QStringLiteral(":/styles/dark.qss"));
        if (f.open(QFile::ReadOnly | QFile::Text))
            styleSheet = QString::fromUtf8(f.readAll());
    } else {
        setStyle(QStyleFactory::create(QStringLiteral("windowsvista")));
    }
    setStyleSheet(styleSheet);
}

void Application::openFilesFromCommandLine()
{
    QStringList files;
    const QStringList args = arguments().mid(1);
    for (const QString &arg : args) {
        if (QFileInfo(arg).suffix().compare(QStringLiteral("pdf"), Qt::CaseInsensitive) == 0
            || QFile::exists(arg))
            files.append(arg);
    }
    if (!files.isEmpty())
        emit filesRequested(files);
}

bool Application::event(QEvent *event)
{
    if (event->type() == QEvent::FileOpen) {
        auto *openEvent = static_cast<QFileOpenEvent *>(event);
        emit filesRequested(QStringList(openEvent->file()));
        return true;
    }
    return QApplication::event(event);
}
