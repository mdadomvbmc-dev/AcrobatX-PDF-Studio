#pragma once

#include <QDialog>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>

#include "settings/Settings.h"

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(Settings *settings, QWidget *parent = nullptr);

signals:
    void settingsApplied();

private slots:
    void apply();

private:
    void load();
    void buildUi();

    Settings *m_settings;
    QComboBox *m_theme;
    QComboBox *m_zoom;
    QComboBox *m_viewMode;
    QCheckBox *m_smoothScrolling;
    QCheckBox *m_rememberDocuments;
    QSpinBox *m_cacheBudget;
    QSpinBox *m_thumbnailCacheBudget;
};
