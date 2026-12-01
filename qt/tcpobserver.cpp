#include "tcpobserver.h"

#include <QJsonDocument>
#include <QStringDecoder>

namespace {
constexpr qint64 maxLineBytes = 16384;
constexpr int initialTimeoutMs = 5000;
constexpr int snapshotTimeoutMs = 500;
}

TcpObserver::TcpObserver(const QString &host, quint16 port, QObject *parent)
    : QObject(parent), host(host), port(port)
{
    socket.setReadBufferSize(maxLineBytes);
    deadline.setSingleShot(true);
    deadline.setTimerType(Qt::PreciseTimer);
    retry.setSingleShot(true);
    connect(&retry, &QTimer::timeout, this, &TcpObserver::connectToServer);
    connect(&socket, &QTcpSocket::connected, this, [this] {
        deadline.start(initialTimeoutMs);
        setState(State::Waiting);
    });
    connect(&socket, &QTcpSocket::readyRead, this, &TcpObserver::readAvailable);
    connect(&socket, &QTcpSocket::disconnected, this, [this] {
        loseConnection(tr("TCP 연결 종료"));
    });
    connect(&socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        loseConnection(socket.errorString());
    });
    connect(&deadline, &QTimer::timeout, this, [this] {
        if (state() == State::Fresh)
            setState(State::Stale);
        else
            loseConnection(state() == State::Connecting ? tr("TCP 연결 시간 초과") : tr("첫 스냅샷 수신 시간 초과"));
    });
}

TcpObserver::~TcpObserver()
{
    socket.disconnect(this);
    socket.abort();
}

void TcpObserver::start()
{
    connectToServer();
}

void TcpObserver::connectToServer()
{
    errorText.clear();
    setState(State::Connecting);
    deadline.start(initialTimeoutMs);
    socket.connectToHost(host, port);
}

void TcpObserver::setState(State state)
{
    if (connectionState == state)
        return;
    connectionState = state;
    emit statusChanged();
}

void TcpObserver::loseConnection(const QString &reason)
{
    if (state() == State::Disconnected)
        return;
    deadline.stop();
    errorText = reason;
    streamId.clear();
    streamSource.clear();
    lastSequence = -1;
    line.clear();
    setState(State::Disconnected);
    socket.abort();
    retry.start(retryMs);
    retryMs = qMin(5000, retryMs * 2);
}

void TcpObserver::readAvailable()
{
    while (socket.bytesAvailable() && state() != State::Disconnected) {
        line += socket.readLine(maxLineBytes + 1 - line.size());
        if (line.endsWith('\n') && acceptLine(line)) {
            line.clear();
            continue;
        }
        if (line.endsWith('\n') || line.size() >= maxLineBytes) {
            loseConnection(tr("TCP 메시지 규격 오류"));
            return;
        }
    }
}

bool TcpObserver::acceptLine(const QByteArray &line)
{
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString decoded = utf8(line);
    if (utf8.hasError() || decoded.isEmpty())
        return false;

    const auto document = QJsonDocument::fromJson(line);
    if (!document.isObject())
        return false;
    const auto envelope = document.object();
    const QString type = envelope.value("type").toString();
    const QString id = envelope.value("stream_id").toString();
    const QString source = envelope.value("source").toString();
    const qint64 sequence = envelope.value("stream_seq").toInteger(-1);
    const qint64 monoMs = envelope.value("mono_ms").toInteger(-1);
    const auto payload = envelope.value("data");
    const auto data = payload.toObject();
    if (envelope.value("schema") != "can-do/1.1" || id.isEmpty() || source.isEmpty() ||
        type.isEmpty() || monoMs < 0 || !payload.isObject())
        return false;

    if (streamId.isEmpty()) {
        if (type != "hello" || sequence != 0 || data.value("protocol") != "2.1")
            return false;
        streamId = id;
        streamSource = source;
        lastSequence = sequence;
        emit statusChanged();
        return true;
    }

    if (id != streamId || source != streamSource || sequence <= lastSequence || type == "hello")
        return false;
    if (state() == State::Waiting && type != "snapshot")
        return false;
    lastSequence = sequence;

    if (type == "snapshot") {
        const auto motor = data.value("motor").toObject();
        const auto operatorState = data.value("operator").toObject();
        const auto test = data.value("test").toObject();
        if (!motor.value("state").isString() || !motor.value("mode").isString() ||
            !motor.value("link").isString() || !motor.value("sample").isObject() ||
            !operatorState.value("link").isString() || !test.value("status").isString() ||
            !data.value("services").isObject())
            return false;
        deadline.start(snapshotTimeoutMs);
        retryMs = 1000;
        // Deliver the first new snapshot before notifying views that the stream is fresh.
        const bool stateChanged = connectionState != State::Fresh;
        connectionState = State::Fresh;
        emit packetReceived(type, data, monoMs);
        if (stateChanged)
            emit statusChanged();
    } else if (type == "event" || type == "service") {
        emit packetReceived(type, data, monoMs);
    }
    return true;
}
