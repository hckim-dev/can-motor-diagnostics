#include "tcpobserver.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QStringDecoder>
#include <QUuid>

namespace {
constexpr qint64 maxLineBytes = 16384;
constexpr int initialTimeoutMs = 5000;
constexpr int snapshotTimeoutMs = 500;
constexpr int heartbeatMs = 100;
constexpr int commandTimeoutMs = 2000;

using Command = TcpObserver::Command;
QString opcode(Command command)
{
    switch (command) {
    case Command::ArmTest:
        return QStringLiteral("ARM_TEST");
    case Command::StartReal:
        return QStringLiteral("START_REAL");
    case Command::Stop:
        return QStringLiteral("STOP");
    case Command::Reset:
        return QStringLiteral("RESET");
    }
    return { };
}
} // namespace

TcpObserver::TcpObserver(const QString& host, quint16 port, QObject* parent, Profile profile)
    : QObject(parent)
    , selectedProfile(profile)
    , host(host)
    , port(port)
{
    socket.setReadBufferSize(maxLineBytes);
    deadline.setSingleShot(true);
    deadline.setTimerType(Qt::PreciseTimer);
    retry.setSingleShot(true);
    heartbeat.setInterval(heartbeatMs);
    heartbeat.setTimerType(Qt::PreciseTimer);
    connect(&heartbeat, &QTimer::timeout, this, [this] {
        if (snapshotIsCurrent())
            sendControl("control_heartbeat");
    });
    connect(&retry, &QTimer::timeout, this, &TcpObserver::connectToServer);
    connect(&socket, &QTcpSocket::connected, this, [this] {
        deadline.start(initialTimeoutMs);
        setState(State::Waiting);
    });
    connect(&socket, &QTcpSocket::readyRead, this, &TcpObserver::readAvailable);
    connect(&socket, &QTcpSocket::disconnected, this, [this] { loseConnection(tr("TCP 연결 종료")); });
    connect(&socket, &QTcpSocket::errorOccurred, this,
        [this](QAbstractSocket::SocketError) { loseConnection(socket.errorString()); });
    connect(&deadline, &QTimer::timeout, this, [this] {
        if (state() == State::Fresh) {
            heartbeat.stop();
            lastSnapshot = { };
            setState(State::Stale);
        } else
            loseConnection(state() == State::Connecting ? tr("TCP 연결 시간 초과")
                                                        : tr("첫 스냅샷 수신 시간 초과"));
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

void TcpObserver::loseConnection(const QString& reason)
{
    if (state() == State::Disconnected)
        return;
    deadline.stop();
    heartbeat.stop();
    if (pending.contains(latestId)) {
        latestStatus = "UNKNOWN_OUTCOME";
        latestReason = "TCP_DISCONNECTED";
    }
    pending.clear();
    waitingForStopState = false;
    latestId.clear();
    lastSnapshot = { };
    controlAllowed = false;
    waitForNextSnapshot = false;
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

bool TcpObserver::acceptLine(const QByteArray& line)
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
    if (envelope.value("schema") != "can-do/1.1" || id.isEmpty() || source.isEmpty() || type.isEmpty() || monoMs < 0 || !payload.isObject())
        return false;

    if (streamId.isEmpty()) {
        if (type != "hello" || sequence != 0 || data.value("protocol") != "2.1")
            return false;
        const QString session = data.value("backend_session").toString();
        if (session.isEmpty() || session != backendSession) {
            backendSession = session;
            emit backendSessionChanged();
        }
        streamId = id;
        streamSource = source;
        latestCommand.clear();
        latestStatus.clear();
        latestReason.clear();
        latestStopState.clear();
        const auto capabilityField = data.value("capabilities");
        const auto capabilities = capabilityField.toArray();
        const bool readOnly = source == "replay" || capabilities.contains("replay") || capabilities.contains("diagnostics_read_only");
        const bool mock = selectedProfile == Profile::ArmMock || selectedProfile == Profile::VirtualCan;
        controlAllowed = capabilityField.isArray() && !readOnly && ((mock && source == "mock" && capabilities.isEmpty()) || (selectedProfile == Profile::PowerOffTest && source == "live" && (capabilities.isEmpty() || capabilities.contains("can_control"))));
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
        if (!motor.value("state").isString() || !motor.value("mode").isString() || !motor.value("link").isString() || !motor.value("sample").isObject() || !operatorState.value("link").isString() || !test.value("status").isString() || !data.value("services").isObject())
            return false;
        deadline.start(snapshotTimeoutMs);
        retryMs = 1000;
        // Deliver the first new snapshot before notifying views that the stream is fresh.
        const bool stateChanged = connectionState != State::Fresh;
        connectionState = State::Fresh;
        lastSnapshot = data;
        snapshotAge.start();
        waitForNextSnapshot = false;
        if (controlAllowed && !heartbeat.isActive())
            startHeartbeat();
        if (state() != State::Fresh)
            return true;
        emit packetReceived(type, data, monoMs);
        if (stateChanged)
            emit statusChanged();
    } else if (type == "control_result") {
        finishCommand(data.value("request_id").toString(), data.value("status").toString(),
            data.value("reason").toString());
    } else if (type == "stop_confirmation") {
        const auto stopState = data.value("stop_state").toString();
        if (waitingForStopState && data.value("request_id") == latestId
            && data.value("motor_epoch").toInteger() > 0
            && (stopState == "STOPPED" || stopState == "FAULT")) {
            latestStopState = stopState;
            waitingForStopState = false;
            emit commandChanged();
        }
    } else if (type == "event" || type == "service") {
        emit packetReceived(type, data, monoMs);
    }
    return true;
}

bool TcpObserver::snapshotIsCurrent() const
{
    return state() == State::Fresh && snapshotAge.elapsed() < snapshotTimeoutMs;
}

void TcpObserver::startHeartbeat()
{
    if (sendControl("control_heartbeat"))
        heartbeat.start();
}

bool TcpObserver::sendControl(const QString& type, QJsonObject data)
{
    if (!controlAllowed || socket.state() != QAbstractSocket::ConnectedState)
        return false;
    data.insert("stream_id", streamId);
    const QJsonObject envelope { { "schema", "can-do/1.1" }, { "type", type }, { "data", data } };
    const auto bytes = QJsonDocument(envelope).toJson(QJsonDocument::Compact) + '\n';
    // An unsent heartbeat must not accumulate ahead of a later command.
    if (socket.bytesToWrite() > 0 && type == "control_heartbeat")
        return false;
    if (socket.write(bytes) == bytes.size())
        return true;
    loseConnection(tr("TCP 송신 실패"));
    return false;
}

bool TcpObserver::canRequest(Command command) const
{
    if (!controlAllowed || (state() != State::Fresh && state() != State::Stale))
        return false;
    if (command == Command::Stop)
        return selectedProfile != Profile::ArmMock && !pending.values().contains(Command::Stop);
    if (!snapshotIsCurrent() || !pending.isEmpty() || waitForNextSnapshot)
        return false;
    if (selectedProfile == Profile::ArmMock && command != Command::ArmTest)
        return false;
    if (command == Command::StartReal && selectedProfile != Profile::VirtualCan)
        return false;

    const auto motor = lastSnapshot.value("motor").toObject();
    const auto op = lastSnapshot.value("operator").toObject();
    const auto emergency = op.value("estop_active");
    const auto mode = motor.value("mode");
    const auto motorState = motor.value("state");
    const bool modeKnown = mode == "REAL" || mode == "TEST";
    const bool emergencyPermits = emergency == false || (command == Command::ArmTest && emergency.isNull());
    if (motor.value("link") != "fresh" || op.value("link") != "fresh" || op.value("controls_ready") != true || !modeKnown || !emergencyPermits)
        return false;
    if (selectedProfile == Profile::PowerOffTest && mode != "TEST")
        return false;
    if (command == Command::Reset)
        return motorState == "FAULT";
    if (motorState != "STOPPED" || motor.value("fault_mask").toInteger(-1) != 0)
        return false;
    if (command == Command::StartReal)
        return mode == "REAL";
    return mode == "TEST";
}

void TcpObserver::request(Command command, int argument)
{
    if (!canRequest(command) || (command == Command::StartReal ? (argument < 1 || argument > maxTargetRpm) : argument != 0))
        return;
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    latestId = id;
    latestCommand = opcode(command);
    latestStatus.clear();
    latestReason.clear();
    latestStopState.clear();
    waitingForStopState = command == Command::Stop;
    pending.insert(id, command);
    if (sendControl("control_request",
            { { "request_id", id }, { "opcode", latestCommand }, { "argument", argument } })) {
        QTimer::singleShot(commandTimeoutMs, Qt::PreciseTimer, this,
            [this, id] {
                finishCommand(id, "UNKNOWN_OUTCOME", "RESULT_TIMEOUT");
                if (id == latestId && waitingForStopState) {
                    waitingForStopState = false;
                    emit commandChanged();
                }
            });
        emit commandChanged();
    } else if (pending.contains(id)) {
        waitingForStopState = false;
        finishCommand(id, "UNKNOWN_OUTCOME", "TCP_DISCONNECTED");
    }
}

void TcpObserver::finishCommand(const QString& id, const QString& status, const QString& reason)
{
    if (!pending.contains(id))
        return;
    const bool accepted = status == "ACCEPTED";
    if (!accepted && status != "COMPLETED" && status != "REJECTED" && status != "FAILED" && status != "UNKNOWN_OUTCOME")
        return;
    if (!accepted) {
        pending.remove(id);
        waitForNextSnapshot = true;
    }
    if (id == latestId) {
        latestStatus = status;
        latestReason = reason;
    }
    emit commandChanged();
}

QString TcpObserver::commandStatus() const
{
    if (latestCommand.isEmpty())
        return { };
    QString status;
    if (latestStatus == "ACCEPTED")
        status = tr("수락 · 완료 대기");
    else if (latestStatus == "COMPLETED")
        status = tr("처리 완료");
    else if (latestStatus == "REJECTED")
        status = tr("거부");
    else if (latestStatus == "FAILED")
        status = tr("실패");
    else if (latestStatus == "UNKNOWN_OUTCOME")
        status = tr("결과 미확인");
    else
        status = tr("응답 대기");
    auto text = latestCommand + QStringLiteral(" · ") + status
        + (latestReason.isEmpty() ? QString() : QStringLiteral(" · ") + latestReason);
    if (latestCommand == "STOP") {
        if (waitingForStopState)
            text += tr("\nMCU 상태 확인 대기");
        else if (latestStopState.isEmpty())
            text += tr("\nMCU 정지 상태 미확인");
        else
            text += tr("\nMCU 상태 확인 (%1)").arg(latestStopState);
    }
    return text;
}
