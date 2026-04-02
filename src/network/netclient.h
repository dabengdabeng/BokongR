#ifndef NETCLIENT_H
#define NETCLIENT_H

#include <QObject>
#include <QTcpSocket>

class NetClient : public QObject {
    Q_OBJECT
public:
    explicit NetClient(QObject* parent = nullptr);

    void connectTo(const QString& ip, quint16 port);
    void disconnect();
    bool isConnected() const;
    void send(const QByteArray& data);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString& msg);
    void dataReceived(const QByteArray& data);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError err);

private:
    QTcpSocket* m_socket;
};

#endif // NETCLIENT_H
