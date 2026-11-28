#pragma once

#include <QApplication>

#include <memory>

class Settings;

class Application : public QApplication
{
    Q_OBJECT

public:
    Application(int &argc, char **argv);
    ~Application() override;

    Settings *settings() const { return m_settings.get(); }

    void applyTheme();
    void openFilesFromCommandLine();

signals:
    void filesRequested(const QStringList &paths);

protected:
    bool event(QEvent *event) override;

private:
    std::shared_ptr<Settings> m_settings;
};
