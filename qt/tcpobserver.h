#ifndef TCPOBSERVER_H
#define TCPOBSERVER_H

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

class TcpObserver : public QObject {
    Q_OBJECT

public:
    enum class State { Connecting,
        Waiting,
        Fresh,
        Stale,
        Disconnected };

    enum class Profile { Observe,
        ArmMock,
        VirtualCan,
        PowerOffTest };
    enum class Command { ArmTest,
        StartReal,
        Stop,
        Reset };
    static constexpr int maxTargetRpm = 32767;

    TcpObserver(const QString& host, quint16 port, QObject* parent = nullptr,
        Profile profile = Profile::Observe);
    ~TcpObserver() override;

    void start();
    State state() const { return connectionState; }
    QString source() const { return streamSource; }
    QString error() const { return errorText; }
    Profile profile() const { return selectedProfile; }
    bool controlEnabled() const { return controlAllowed; }
    bool canRequest(Command command) const;
    void request(Command command, int argument = 0);
    QString commandStatus() const;

signals:
    void backendSessionChanged();
    void statusChanged();
    void commandChanged();
    void packetReceived(const QString& type, const QJsonObject& data, qint64 monoMs);

private:
    void connectToServer();
    void setState(State state);
    void loseConnection(const QString& reason);
    void readAvailable();
    bool acceptLine(const QByteArray& line);
    bool snapshotIsCurrent() const;
    void startHeartbeat();
    bool sendControl(const QString& type, QJsonObject data = { });
    void finishCommand(const QString& id, const QString& status, const QString& reason);

    Profile selectedProfile;
    bool controlAllowed = false;
    bool waitForNextSnapshot = false;
    QJsonObject lastSnapshot;
    QElapsedTimer snapshotAge;
    QTimer heartbeat;
    QHash<QString, Command> pending;
    QString latestId;
    QString latestCommand;
    QString latestStatus;
    QString latestReason;
    QString latestStopState;
    bool waitingForStopState = false;

    QString host;
    quint16 port;
    QTcpSocket socket;
    QTimer deadline;
    QTimer retry;
    QByteArray line;
    QString backendSession;
    QString streamId;
    QString streamSource;
    QString errorText;
    qint64 lastSequence = -1;
    State connectionState = State::Disconnected;
    int retryMs = 1000;
};

#endif // TCPOBSERVER_H
