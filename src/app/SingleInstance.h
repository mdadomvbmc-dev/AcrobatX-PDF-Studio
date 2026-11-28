#pragma once

#include <QLocalServer>
#include <QObject>
#include <QStringList>

class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);

    bool tryForwardToRunningInstance(const QStringList &files);
    bool startListening();

signals:
    void filesReceived(const QStringList &paths);

private:
    QString serverName() const;

    QLocalServer *m_server = nullptr;
};
