#ifndef TCPOBSERVER_H
#define TCPOBSERVER_H

#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

class TcpObserver : public QObject
{
    Q_OBJECT

public:
    enum class State { Connecting, Waiting, Fresh, Stale, Disconnected };

    TcpObserver(const QString &host, quint16 port, QObject *parent = nullptr);
    ~TcpObserver() override;
    void start();
    State state() const { return connectionState; }
    QString source() const { return streamSource; }
    QString error() const { return errorText; }

signals:
    void statusChanged();
    void packetReceived(const QString &type, const QJsonObject &data, qint64 monoMs);

private:
    void connectToServer();
    void setState(State state);
    void loseConnection(const QString &reason);
    void readAvailable();
    bool acceptLine(const QByteArray &line);
    QString host;
    quint16 port;
    QTcpSocket socket;
    QTimer deadline;
    QTimer retry;
    QByteArray line;
    QString streamId;
    QString streamSource;
    QString errorText;
    qint64 lastSequence = -1;
    State connectionState = State::Disconnected;
    int retryMs = 1000;
};

#endif
