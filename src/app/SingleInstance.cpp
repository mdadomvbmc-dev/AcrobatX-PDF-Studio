#include "app/SingleInstance.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QLocalSocket>

namespace {

constexpr int ConnectTimeoutMs = 300;
constexpr int WriteTimeoutMs = 1000;

QString userNameKey()
{
    QString user = QString::fromLocal8Bit(qgetenv("USERNAME"));
    if (user.isEmpty())
        user = QString::fromLocal8Bit(qgetenv("USER"));
    if (user.isEmpty())
        user = QStringLiteral("default");
    const QByteArray digest = QCryptographicHash::hash(user.toUtf8(), QCryptographicHash::Sha1);
    return QString::fromLatin1(digest.toHex().left(10));
}

} // namespace

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
}

QString SingleInstance::serverName() const
{
    return QStringLiteral("AcrobatX-PDF-Studio-%1").arg(userNameKey());
}

bool SingleInstance::tryForwardToRunningInstance(const QStringList &files)
{
    if (files.isEmpty())
        return false;

    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(ConnectTimeoutMs))
        return false;

    QDataStream stream(&socket);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << files;
    if (!socket.waitForBytesWritten(WriteTimeoutMs))
        return false;

    socket.disconnectFromServer();
    return true;
}

bool SingleInstance::startListening()
{
    const QString name = serverName();
    QLocalServer::removeServer(name);

    m_server = new QLocalServer(this);
    if (!m_server->listen(name))
        return false;

    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server->nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
            connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
                QDataStream stream(socket);
                stream.setVersion(QDataStream::Qt_5_12);
                QStringList files;
                stream >> files;
                if (!files.isEmpty()) {
                    emit filesReceived(files);
                    socket->disconnectFromServer();
                }
            });
        }
    });
    return true;
}
