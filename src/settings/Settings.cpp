#include "settings/Settings.h"

#include "utilities/Paths.h"

#include <QFileInfo>

namespace {
constexpr int MaxRecentDocuments = 15;
constexpr int DefaultCacheBudgetMb = 128;
constexpr int DefaultThumbnailCacheBudgetMb = 48;
} // namespace

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_settings(paths::openSettings())
{
}

Settings::~Settings()
{
    m_settings->sync();
    delete m_settings;
}

Settings::Theme Settings::theme() const
{
    const int value = m_settings->value(QStringLiteral("ui/theme"), int(Theme::System)).toInt();
    switch (value) {
    case 0: return Theme::Light;
    case 1: return Theme::Dark;
    default: return Theme::System;
    }
}

void Settings::setTheme(Theme theme)
{
    m_settings->setValue(QStringLiteral("ui/theme"), int(theme));
}

qreal Settings::defaultZoom() const
{
    return m_settings->value(QStringLiteral("ui/defaultZoom"), 1.0).toReal();
}

void Settings::setDefaultZoom(qreal zoom)
{
    m_settings->setValue(QStringLiteral("ui/defaultZoom"), zoom);
}

int Settings::defaultViewMode() const
{
    return m_settings->value(QStringLiteral("ui/defaultViewMode"), 1).toInt();
}

void Settings::setDefaultViewMode(int mode)
{
    m_settings->setValue(QStringLiteral("ui/defaultViewMode"), mode);
}

bool Settings::smoothScrolling() const
{
    return m_settings->value(QStringLiteral("ui/smoothScrolling"), true).toBool();
}

void Settings::setSmoothScrolling(bool enabled)
{
    m_settings->setValue(QStringLiteral("ui/smoothScrolling"), enabled);
}

bool Settings::rememberDocuments() const
{
    return m_settings->value(QStringLiteral("general/rememberDocuments"), true).toBool();
}

void Settings::setRememberDocuments(bool enabled)
{
    m_settings->setValue(QStringLiteral("general/rememberDocuments"), enabled);
    if (!enabled)
        clearRecentDocuments();
}

int Settings::cacheBudgetMb() const
{
    return m_settings->value(QStringLiteral("performance/pageCacheMb"), DefaultCacheBudgetMb).toInt();
}

void Settings::setCacheBudgetMb(int megabytes)
{
    m_settings->setValue(QStringLiteral("performance/pageCacheMb"),
                         qBound(16, megabytes, 1024));
}

int Settings::thumbnailCacheBudgetMb() const
{
    return m_settings->value(QStringLiteral("performance/thumbnailCacheMb"),
                             DefaultThumbnailCacheBudgetMb).toInt();
}

void Settings::setThumbnailCacheBudgetMb(int megabytes)
{
    m_settings->setValue(QStringLiteral("performance/thumbnailCacheMb"),
                         qBound(8, megabytes, 512));
}

QStringList Settings::recentDocuments() const
{
    return m_settings->value(QStringLiteral("general/recentDocuments")).toStringList();
}

void Settings::addRecentDocument(const QString &path)
{
    QStringList recent = recentDocuments();
    recent.removeAll(path);
    recent.prepend(path);
    while (recent.size() > MaxRecentDocuments)
        recent.removeLast();
    m_settings->setValue(QStringLiteral("general/recentDocuments"), recent);
}

void Settings::clearRecentDocuments()
{
    m_settings->remove(QStringLiteral("general/recentDocuments"));
}

QByteArray Settings::windowGeometry() const
{
    return m_settings->value(QStringLiteral("ui/windowGeometry")).toByteArray();
}

void Settings::setWindowGeometry(const QByteArray &geometry)
{
    m_settings->setValue(QStringLiteral("ui/windowGeometry"), geometry);
}

QByteArray Settings::windowState() const
{
    return m_settings->value(QStringLiteral("ui/windowState")).toByteArray();
}

void Settings::setWindowState(const QByteArray &state)
{
    m_settings->setValue(QStringLiteral("ui/windowState"), state);
}

bool Settings::toolPanelVisible() const
{
    return m_settings->value(QStringLiteral("ui/toolPanelVisible"), true).toBool();
}

void Settings::setToolPanelVisible(bool visible)
{
    m_settings->setValue(QStringLiteral("ui/toolPanelVisible"), visible);
}

void Settings::sync()
{
    m_settings->sync();
}
