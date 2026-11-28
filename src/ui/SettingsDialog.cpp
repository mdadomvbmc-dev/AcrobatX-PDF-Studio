#include "ui/SettingsDialog.h"

#include "file_association/FileAssociation.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>

SettingsDialog::SettingsDialog(Settings *settings, QWidget *parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(tr("Settings"));
    setMinimumWidth(420);
    buildUi();
    load();
}

void SettingsDialog::buildUi()
{
    m_theme = new QComboBox(this);
    m_theme->addItem(tr("Light"));
    m_theme->addItem(tr("Dark"));
    m_theme->addItem(tr("System"));

    m_zoom = new QComboBox(this);
    for (qreal z : { 0.5, 0.75, 1.0, 1.25, 1.5, 2.0 })
        m_zoom->addItem(tr("%1%").arg(int(z * 100)), z);

    m_viewMode = new QComboBox(this);
    m_viewMode->addItem(tr("Single page"), 0);
    m_viewMode->addItem(tr("Continuous"), 1);
    m_viewMode->addItem(tr("Two pages"), 2);

    m_smoothScrolling = new QCheckBox(tr("Enable smooth scrolling"), this);
    m_rememberDocuments = new QCheckBox(tr("Remember recently opened documents"), this);

    m_cacheBudget = new QSpinBox(this);
    m_cacheBudget->setRange(16, 1024);
    m_cacheBudget->setSuffix(tr(" MB"));
    m_cacheBudget->setValue(128);

    m_thumbnailCacheBudget = new QSpinBox(this);
    m_thumbnailCacheBudget->setRange(8, 512);
    m_thumbnailCacheBudget->setSuffix(tr(" MB"));
    m_thumbnailCacheBudget->setValue(48);

    auto *form = new QFormLayout;
    form->addRow(tr("Theme:"), m_theme);
    form->addRow(tr("Default zoom:"), m_zoom);
    form->addRow(tr("Default page layout:"), m_viewMode);
    form->addRow(QString(), m_smoothScrolling);
    form->addRow(QString(), m_rememberDocuments);
    form->addRow(tr("Page cache budget:"), m_cacheBudget);
    form->addRow(tr("Thumbnail cache budget:"), m_thumbnailCacheBudget);

    QPushButton *clearRecent = new QPushButton(tr("Clear Recent Documents"), this);
    connect(clearRecent, &QPushButton::clicked, this, [this] {
        m_settings->clearRecentDocuments();
        QMessageBox::information(this, tr("Settings"),
                                 tr("Recent documents have been cleared."));
    });

#ifdef Q_OS_WIN
    QPushButton *setAssociation = new QPushButton(tr("Set as Default PDF Viewer (current user)"), this);
    connect(setAssociation, &QPushButton::clicked, this, [this] {
        if (FileAssociation::registerAsPdfHandler(QApplication::applicationFilePath()))
            QMessageBox::information(this, tr("Settings"),
                                     tr("AcrobatX PDF Studio is now registered as a PDF viewer "
                                        "for the current user."));
        else
            QMessageBox::warning(this, tr("Settings"),
                                 tr("The PDF association could not be updated."));
    });
#endif

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::apply);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(clearRecent);
#ifdef Q_OS_WIN
    layout->addWidget(setAssociation);
#endif
    layout->addWidget(buttons);
}

void SettingsDialog::load()
{
    m_theme->setCurrentIndex(int(m_settings->theme()));
    int zoomIndex = m_zoom->findData(m_settings->defaultZoom());
    if (zoomIndex < 0)
        zoomIndex = 2;
    m_zoom->setCurrentIndex(zoomIndex);
    m_viewMode->setCurrentIndex(m_settings->defaultViewMode());
    m_smoothScrolling->setChecked(m_settings->smoothScrolling());
    m_rememberDocuments->setChecked(m_settings->rememberDocuments());
    m_cacheBudget->setValue(m_settings->cacheBudgetMb());
    m_thumbnailCacheBudget->setValue(m_settings->thumbnailCacheBudgetMb());
}

void SettingsDialog::apply()
{
    m_settings->setTheme(Settings::Theme(m_theme->currentIndex()));
    m_settings->setDefaultZoom(m_zoom->currentData().toReal());
    m_settings->setDefaultViewMode(m_viewMode->currentIndex());
    m_settings->setSmoothScrolling(m_smoothScrolling->isChecked());
    m_settings->setRememberDocuments(m_rememberDocuments->isChecked());
    m_settings->setCacheBudgetMb(m_cacheBudget->value());
    m_settings->setThumbnailCacheBudgetMb(m_thumbnailCacheBudget->value());
    m_settings->sync();
    emit settingsApplied();
    accept();
}
