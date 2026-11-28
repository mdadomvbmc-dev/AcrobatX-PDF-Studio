#include "file_association/FileAssociation.h"

#ifdef Q_OS_WIN

#include <QSettings>
#include <QApplication>
#include <QDir>

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

namespace {

constexpr const char *ProgId = "AcrobatXPDFStudio.Document";

void notifyShell()
{
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

} // namespace

namespace FileAssociation {

bool isRegisteredAsPdfHandler()
{
    QSettings userClasses(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"),
                          QSettings::NativeFormat);
    const QString current = userClasses.value(QStringLiteral(".pdf/Default")).toString();
    return current == QLatin1String(ProgId);
}

bool registerAsPdfHandler(const QString &executablePath)
{
    QSettings userClasses(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"),
                          QSettings::NativeFormat);

    const QString command = QStringLiteral("\"%1\" \"%2\"")
                                .arg(QDir::toNativeSeparators(executablePath),
                                     QLatin1String("%1"));

    userClasses.setValue(QStringLiteral("AcrobatXPDFStudio.Document/Default"),
                         QStringLiteral("AcrobatX PDF Studio Document"));
    userClasses.setValue(QStringLiteral("AcrobatXPDFStudio.Document/shell/open/command/Default"),
                         command);
    userClasses.setValue(
        QStringLiteral("AcrobatXPDFStudio.Document/DefaultIcon/Default"),
        QStringLiteral("\"%1\",0").arg(QDir::toNativeSeparators(executablePath)));
    userClasses.setValue(QStringLiteral(".pdf/Default"), QLatin1String(ProgId));
    userClasses.setValue(QStringLiteral(".pdf/OpenWithProgids/AcrobatXPDFStudio.Document"),
                         QString());
    userClasses.sync();

    notifyShell();
    return userClasses.status() == QSettings::NoError;
}

void unregisterPdfHandler()
{
    QSettings userClasses(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"),
                          QSettings::NativeFormat);

    if (userClasses.value(QStringLiteral(".pdf/Default")).toString() == QLatin1String(ProgId))
        userClasses.remove(QStringLiteral(".pdf"));
    userClasses.remove(QStringLiteral("AcrobatXPDFStudio.Document"));
    userClasses.sync();

    notifyShell();
}

} // namespace FileAssociation

#else // Q_OS_WIN

namespace FileAssociation {

bool isRegisteredAsPdfHandler() { return false; }
bool registerAsPdfHandler(const QString &) { return false; }
void unregisterPdfHandler() {}

} // namespace FileAssociation

#endif // Q_OS_WIN
