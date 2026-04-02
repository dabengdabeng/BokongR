#include "netclient.h"

NetClient::NetClient(QObject* parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
{
    connect(m_socket, &QTcpSocket::connected,
            this, &NetClient::onConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &NetClient::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead,
            this, &NetClient::onReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred,
            this, &NetClient::onError);
}

void NetClient::connectTo(const QString& ip, quint16 port)
{
    m_socket->abort();
    m_socket->connectToHost(ip, port);
}

void NetClient::disconnect()
{
    m_socket->abort();
}

bool NetClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void NetClient::send(const QByteArray& data)
{
    if (isConnected()) {
        m_socket->write(data);
        m_socket->flush();
    }
}

void NetClient::onConnected()
{
    emit connected();
}

void NetClient::onDisconnected()
{
    emit disconnected();
}

void NetClient::onReadyRead()
{
    emit dataReceived(m_socket->readAll());
}

void NetClient::onError(QAbstractSocket::SocketError err)
{
    Q_UNUSED(err)
    emit errorOccurred(m_socket->errorString());
}
