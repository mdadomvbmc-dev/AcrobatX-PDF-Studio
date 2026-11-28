#pragma once

#include <QObject>
#include <QStringList>
#include <QSettings>

class Settings : public QObject
{
    Q_OBJECT

public:
    enum class Theme
    {
        Light,
        Dark,
        System
    };

    explicit Settings(QObject *parent = nullptr);
    ~Settings() override;

    Theme theme() const;
    void setTheme(Theme theme);

    qreal defaultZoom() const;
    void setDefaultZoom(qreal zoom);

    int defaultViewMode() const; // geometry::ViewMode as int
    void setDefaultViewMode(int mode);

    bool smoothScrolling() const;
    void setSmoothScrolling(bool enabled);

    bool rememberDocuments() const;
    void setRememberDocuments(bool enabled);

    int cacheBudgetMb() const;
    void setCacheBudgetMb(int megabytes);

    int thumbnailCacheBudgetMb() const;
    void setThumbnailCacheBudgetMb(int megabytes);

    QStringList recentDocuments() const;
    void addRecentDocument(const QString &path);
    void clearRecentDocuments();

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    QByteArray windowState() const;
    void setWindowState(const QByteArray &state);

    bool toolPanelVisible() const;
    void setToolPanelVisible(bool visible);

    void sync();

private:
    QSettings *m_settings;
};
