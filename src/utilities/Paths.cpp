#include "utilities/Paths.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace paths {

bool isPortable()
{
    const QString flag = QApplication::applicationDirPath() + QStringLiteral("/portable.ini");
    return QFile::exists(flag);
}

QSettings *openSettings()
{
    if (isPortable()) {
        const QString ini = QApplication::applicationDirPath()
                            + QStringLiteral("/acrobatx-settings.ini");
        return new QSettings(ini, QSettings::IniFormat);
    }
    return new QSettings(QStringLiteral("AcrobatX"), QStringLiteral("PDFStudio"));
}

QString defaultSaveLocation()
{
    QSettings *settings = openSettings();
    const QString value = settings->value(QStringLiteral("general/defaultSaveLocation")).toString();
    delete settings;
    if (!value.isEmpty() && QDir(value).exists())
        return value;
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

void setDefaultSaveLocation(const QString &path)
{
    QSettings *settings = openSettings();
    settings->setValue(QStringLiteral("general/defaultSaveLocation"), path);
    delete settings;
}

} // namespace paths
