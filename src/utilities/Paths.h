#pragma once

#include <QString>
#include <QSettings>

namespace paths {

// Returns true when the application should behave as a portable edition
// (settings stored next to the executable instead of the user profile).
bool isPortable();

QSettings *openSettings();

QString defaultSaveLocation();
void setDefaultSaveLocation(const QString &path);

} // namespace paths
