#include "../mainwindow.h"
#include "../tcpobserver.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTableWidget>
#include <QTcpServer>
#include <QTest>
#include <QTextEdit>
#include <QUuid>

namespace {
QByteArray packet(const QString& type, int sequence, const QJsonObject& data, const QString& id = "first",
    const QString& source = "mock")
{
    return QJsonDocument(QJsonObject { { "schema", "can-do/1.1" },
                             { "type", type },
                             { "stream_id", id },
                             { "stream_seq", sequence },
                             { "source", source },
                             { "mono_ms", sequence * 100 },
                             { "data", data } })
               .toJson(QJsonDocument::Compact)
        + '\n';
}

QByteArray hello(const QString& id = "first", const QString& source = "mock",
    const QJsonArray& capabilities = { })
{
    return packet("hello", 0, { { "protocol", "2.1" }, { "capabilities", capabilities } }, id, source);
}

QJsonObject snapshot(int actualRpm, const QString& link = "fresh", const QString& run = "run-1",
    const QString& status = "RUNNING", const QString& mode = "TEST",
    const QString& sampleMode = "TEST")
{
    return {
        { "motor", QJsonObject { { "mode", mode }, { "state", "FAULT" }, { "link", link }, { "fault_mask", 2 }, { "sample", QJsonObject { { "actual_rpm", actualRpm }, { "target_rpm", 300 }, { "current_ma", QJsonValue() }, { "bus_mv", 12234 }, { "sample_mode", sampleMode }, { "synthetic", sampleMode == "TEST" } } } } },
        { "operator", QJsonObject { { "link", "fresh" }, { "estop_active", false } } },
        { "services", QJsonObject { { "fpga", "OK" }, { "can", "OK" }, { "log", "OK" } } },
        { "test", QJsonObject { { "run_id", run }, { "scenario_id", 2 }, { "status", status }, { "reason", "대기" } } }
    };
}

QJsonObject verdictEvent(const QString& id, const QString& run, const QString& result = "PASS")
{
    return { { "event_id", id },
        { "category", "test" },
        { "code", result },
        { "context", QJsonObject { { "run_id", run }, { "result", result }, { "reason", "진단 근거" }, { "timing_source", "fpga_gpio" }, { "latency_us", 0 }, { "limit_us", 300000 }, { "evidence_saved", true } } } };
}

QJsonObject controlSnapshot(const QString& mode = "TEST", const QString& state = "STOPPED", bool ready = true)
{
    auto view = snapshot(0, "fresh", "run-1", "IDLE", mode, mode);
    auto motor = view.value("motor").toObject();
    motor.insert("state", state);
    motor.insert("fault_mask", state == "FAULT" ? 2 : 0);
    view.insert("motor", motor);
    view.insert("operator", QJsonObject { { "link", ready ? "fresh" : "offline" }, { "controls_ready", ready }, { "estop_active", false } });
    return view;
}

struct ControlMessages {
    QJsonArray heartbeats;
    QJsonArray requests;

    void read(QTcpSocket* peer)
    {
        while (peer->canReadLine()) {
            const auto frame = QJsonDocument::fromJson(peer->readLine()).object();
            const auto data = frame.value("data").toObject();
            if (frame.value("schema") != "can-do/1.1")
                continue;
            if (frame.value("type") == "control_heartbeat")
                heartbeats.append(data);
            else if (frame.value("type") == "control_request")
                requests.append(data);
        }
    }
};

QString label(const MainWindow& window, const char* name)
{
    return window.findChild<QLabel*>(name)->text();
}
} // namespace

class TcpDashboardCheck : public QObject {
    Q_OBJECT

private slots:
    void framesAndRecovery();
    void verdictAcrossBackendSessions();
    void independentlyReportedFaultAndEstop();
    void frameLimitsAndValidation();
    void partialSamplesAndGraph();
    void verdictSurvivesEventHistoryLimit();
    void armCommandAndBackendState();
    void fpgaBatchProgress();
    void liveMeasurementTextFits();
    void liveControlsFitCompactView();
    void invalidRpmDoesNotStart();
    void virtualStartStopAndReconnect();
    void stopConfirmationOrder();
    void readOnlyOverridesProfile();
    void rejectsCommandBeforeExpiryTimerRuns();
    void commandPreconditions_data();
    void commandPreconditions();
    void backendInterop();
    void backendControlInterop();
    void noEdgeDemoInterop();
    void realTestDemoInterop();
};

void TcpDashboardCheck::framesAndRecovery()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    QTRY_VERIFY(label(window, "service0").contains("상태 대기"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    for (const char* name : { "primary", "stop", "reset" })
        QVERIFY(!window.findChild<QPushButton*>(name)->isEnabled());
    QVERIFY(window.findChild<QComboBox*>("sceneSelector")->isHidden());
    QVERIFY(!window.findChild<QLabel*>("service4"));

    const auto first = hello() + packet("snapshot", 1, snapshot(0));
    const auto split = first.indexOf(QByteArray("대기")) + 1;
    QVERIFY(split > 0);
    peer->write(first.left(split));
    QTest::qWait(40);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    peer->write(
        first.mid(split) + packet("event", 2, verdictEvent("unique", "run-1")) + packet("event", 3, verdictEvent("unique", "run-1", "FAIL")) + packet("event", 4, verdictEvent("previous", "older", "FAIL")) + packet("event", 5, { { "event_id", "link1" }, { "category", "link" }, { "code", "LINK_CHANGED" }, { "context", QJsonObject { { "link", "motor" }, { "previous", "stale" }, { "current", "fresh" } } } }) + packet("event", 6, { { "event_id", "fault1" }, { "category", "fault" }, { "code", "MOTOR_FAULT_CHANGED" }, { "context", QJsonObject { { "fault_mask", 2 } } } }) + packet("service", 7, { { "name", "fpga" }, { "status", "DEGRADED" }, { "reason", "SEQ_GAP" } }));
    QTRY_VERIFY(label(window, "service2").contains("주의"));
    QCOMPARE(window.findChild<QLabel*>("service2")->toolTip(), QString("SEQ_GAP"));
    QCOMPARE(label(window, "metric0"), QString("0"));
    QCOMPARE(label(window, "metric2"), QStringLiteral("—"));
    QCOMPARE(label(window, "metric3"), QString("12.234"));
    QVERIFY(label(window, "rpmSource").contains("시험 신호 RPM"));
    QVERIFY(label(window, "motorState").contains("FAULT"));
    QVERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(label(window, "scenario").contains("NO_EDGE"));
    QVERIFY(label(window, "latency").contains("0 ms"));
    QVERIFY(!label(window, "latency").startsWith("FPGA 응답   —"));
    QVERIFY(window.findChild<QTextEdit*>("reason")->toPlainText().contains("증거 저장됨"));
    QCOMPARE(window.findChild<QLabel*>("event3_1")->toolTip(), QString("test"));
    QVERIFY(window.findChild<QLabel*>("event4_1")->toolTip().isEmpty());

    peer->write(packet("snapshot", 8, snapshot(610, "stale")));
    QTRY_VERIFY(label(window, "service1").contains("만료"));
    QVERIFY(!label(window, "service0").contains("만료"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    peer->write(packet("snapshot", 9, snapshot(-610, "fresh", "run-2", "RUNNING", "REAL", "REAL")));
    QTRY_COMPARE(label(window, "metric0"), QString("-610"));
    QVERIFY(label(window, "rpmSource").contains("실측 RPM"));
    QVERIFY(label(window, "verdict").contains("시험 진행 중"));
    QTest::qWait(300);
    peer->write(packet("service", 10, { { "name", "log" }, { "status", "DEGRADED" } }));
    QTRY_VERIFY(label(window, "service2").contains("정상"));
    QTRY_VERIFY_WITH_TIMEOUT(label(window, "service0").contains("상태 만료"), 300);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QCOMPARE(peer->bytesAvailable(), 0);
    auto recovered = snapshot(205);
    auto services = recovered.value("services").toObject();
    services.insert("log", "DEGRADED");
    recovered.insert("services", services);
    peer->write(
        packet("service", 11, { { "name", "log" }, { "status", "DEGRADED" }, { "reason", "RECORDING_DELAY" } }));
    QTest::qWait(30);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QVERIFY(window.findChild<QLabel*>("service3")->toolTip().isEmpty());
    peer->write(packet("snapshot", 12, recovered));
    QTRY_COMPARE(label(window, "metric0"), QString("205"));
    QCOMPARE(window.findChild<QLabel*>("service3")->toolTip(), QString("RECORDING_DELAY"));
    peer->disconnectFromHost();
    QTRY_VERIFY(label(window, "service0").contains("끊김"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));

    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    auto* replacement = server.nextPendingConnection();
    replacement->write(hello("second", "replay"));
    QTRY_VERIFY(label(window, "source").contains("재생"));
    QVERIFY(label(window, "service0").contains("상태 대기"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    auto replaySnapshot = recovered;
    const auto replayValues = snapshot(111, "fresh", "run-1", "PASS");
    replaySnapshot.insert("motor", replayValues.value("motor"));
    replaySnapshot.insert("test", replayValues.value("test"));
    replacement->write(packet("snapshot", 1, replaySnapshot, "second", "replay") + packet("event", 2, verdictEvent("unique", "run-1"), "second", "replay"));
    QTRY_COMPARE(label(window, "metric0"), QString("111"));
    QVERIFY(window.findChild<QLabel*>("replayCaption")->isVisible());
    QCOMPARE(label(window, "service3"), QStringLiteral("기록 주의"));
    for (const char* name : { "service0", "replayCaption", "service1", "service2", "service3" }) {
        const auto* status = window.findChild<QLabel*>(name);
        QVERIFY(status->fontMetrics().horizontalAdvance(status->text()) <= status->contentsRect().width());
    }
    QVERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(window.findChild<QLabel*>("event4_1")->toolTip().isEmpty());
    QCOMPARE(replacement->bytesAvailable(), 0);
    QVERIFY(window.findChild<QLabel*>("service3")->toolTip().isEmpty());
}

void TcpDashboardCheck::verdictAcrossBackendSessions()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    // Restarting a replay uses a new backend_session with the original run and event IDs.
    const auto openReplay = [](QTcpSocket* peer, const QString& stream, const QString& session,
                                const QString& status) {
        peer->write(
            packet(
                "hello", 0,
                { { "protocol", "2.1" }, { "capabilities", QJsonArray { "replay" } }, { "backend_session", session } },
                stream, "replay")
            + packet("snapshot", 1, snapshot(100, "fresh", "same-run", status), stream, "replay"));
    };
    const auto event = verdictEvent("same-event", "same-run");
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    openReplay(peer, "stream-1", "session-A", "RUNNING");
    peer->write(packet("event", 2, event, "stream-1", "replay"));
    QTRY_VERIFY(label(window, "latency").contains("0 ms"));
    window.resize(1000, 600);
    window.findChild<QPushButton*>("moreEvents")->click();
    QPointer<QDialog> history = window.findChild<QDialog*>("eventHistoryDialog");
    QVERIFY(history && history->isVisible());
    peer->disconnectFromHost();

    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    peer = server.nextPendingConnection();
    openReplay(peer, "stream-2", "session-A", "PASS");
    QTRY_COMPARE(label(window, "metric0"), QString("100"));
    QVERIFY(label(window, "latency").contains("0 ms"));
    QVERIFY(history && history->isVisible());
    peer->disconnectFromHost();

    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    peer = server.nextPendingConnection();
    openReplay(peer, "stream-3", "session-B", "RUNNING");
    QTRY_COMPARE(label(window, "metric0"), QString("100"));
    QVERIFY(!history || !history->isVisible());
    QCOMPARE(label(window, "verdict"), QStringLiteral("시험 진행 중"));
    QVERIFY(!label(window, "latency").contains("0 ms"));
    QVERIFY(window.findChild<QLabel*>("event0_2")->toolTip().isEmpty());
    peer->write(packet("event", 2, event, "stream-3", "replay") + packet("event", 3, event, "stream-3", "replay"));
    QTRY_VERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(label(window, "latency").contains("0 ms"));
    QVERIFY(window.findChild<QLabel*>("event1_2")->toolTip().isEmpty());
}

void TcpDashboardCheck::independentlyReportedFaultAndEstop()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();

    auto noPermit = controlSnapshot("TEST", "STOPPED", false);
    noPermit.insert(
        "operator",
        QJsonObject { { "link", "offline" }, { "estop_active", true }, { "controls_ready", QJsonValue() } });
    peer->write(hello() + packet("snapshot", 1, noPermit));
    QTRY_COMPARE(label(window, "motorState"), QString("STOPPED"));
    QCOMPARE(label(window, "estop"), QStringLiteral("비상정지  작동"));

    auto stateExpired = snapshot(275, "stale");
    stateExpired.insert("operator", QJsonObject { { "link", "offline" }, { "estop_active", QJsonValue() } });
    peer->write(packet("snapshot", 2, stateExpired));
    QTRY_VERIFY(label(window, "service1").contains("만료"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QCOMPARE(label(window, "motorState"), QStringLiteral("UNKNOWN · 고장 0x2"));
    QCOMPARE(label(window, "estop"), QStringLiteral("비상정지  미확인"));

    peer->disconnectFromHost();
    QTRY_VERIFY(label(window, "service0").contains("끊김"));
    QCOMPARE(label(window, "motorState"), QStringLiteral("UNKNOWN · 고장 미확인"));
    QCOMPARE(label(window, "estop"), QStringLiteral("비상정지  미확인"));
}

void TcpDashboardCheck::frameLimitsAndValidation()
{
    auto invalidUtf8 = packet("event", 4, verdictEvent("bad-utf8", "run-1"));
    invalidUtf8.replace("bad-utf8", QByteArray(1, char(0xc3)));
    auto oversized = packet("event", 3, verdictEvent("oversized", "run-1"));
    oversized.insert(oversized.size() - 1, QByteArray(16385 - oversized.size(), ' '));
    const QList<QByteArray> rejectedFrames { oversized,
        QByteArray(16384, ' '),
        QByteArray(16384, ' ') + '\n',
        invalidUtf8,
        packet("event", 4, verdictEvent("old", "run-1"), "other"),
        packet("event", 2, verdictEvent("old", "run-1")),
        packet("snapshot", 3, { }) };
    for (const auto& bad : rejectedFrames) {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        TcpObserver observer("127.0.0.1", server.serverPort());
        QSignalSpy packets(&observer, &TcpObserver::packetReceived);
        observer.start();
        QTRY_VERIFY(server.hasPendingConnections());
        auto* peer = server.nextPendingConnection();

        auto full = hello() + packet("snapshot", 1, snapshot(5));
        auto exact = packet("event", 2, verdictEvent("limit", "run-1"));
        exact.insert(exact.size() - 1, QByteArray(16384 - exact.size(), ' '));
        peer->write(full + exact.left(16383));
        QTRY_COMPARE(observer.state(), TcpObserver::State::Fresh);
        peer->write(exact.right(1));
        QTRY_COMPARE(packets.size(), 2);
        QCOMPARE(observer.state(), TcpObserver::State::Fresh);
        peer->write(bad);
        QTRY_COMPARE(observer.state(), TcpObserver::State::Disconnected);
    }

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    TcpObserver observer("127.0.0.1", server.serverPort());
    observer.start();
    QTRY_VERIFY(server.hasPendingConnections());
    server.nextPendingConnection()->write(hello() + packet("event", 1, verdictEvent("too-early", "run-1")));
    QTRY_COMPARE(observer.state(), TcpObserver::State::Disconnected);
}

void TcpDashboardCheck::partialSamplesAndGraph()
{
    ObservedState model;
    auto previousSnapshot = snapshot(100);
    auto previousServices = previousSnapshot.value("services").toObject();
    previousServices.insert("retired_service", "DISABLED");
    previousSnapshot.insert("services", previousServices);
    QVERIFY(model.receive("snapshot", previousSnapshot, 0));
    QCOMPARE(model.dashboard().value("services").toObject().size(), 3);
    QVERIFY(!model.receive("service", { { "name", "retired_service" }, { "status", "OK" } }, 1));
    model.clearStream();
    QCOMPARE(model.dashboard().value("graph_rpm_target_500ms").toArray().size(), 0);
    QVERIFY(model.receive("snapshot", snapshot(0, "fresh", "run-1", "RUNNING", "TEST", "UNKNOWN"), 0));
    auto view = model.dashboard();
    QCOMPARE(view.value("rpm_source").toString(), QString("UNKNOWN"));
    QCOMPARE(view.value("current_rpm").toInt(-1), 0);
    QVERIFY(view.value("current_ma").isNull());
    QCOMPARE(view.value("graph_rpm_target_500ms").toArray().size(), 61);
    QVERIFY(view.value("graph_rpm_target_500ms").toArray().last().toArray().at(0).isNull());

    QVERIFY(model.receive("snapshot", snapshot(520, "fresh", "run-1", "RUNNING", "REAL", "REAL"), 100));
    view = model.dashboard();
    QCOMPARE(view.value("graph_rpm_target_500ms").toArray().last().toArray().at(0).toInt(), 520);
    QVERIFY(model.receive("snapshot", snapshot(620, "stale", "run-1", "RUNNING", "REAL", "REAL"), 200));
    QVERIFY(model.receive("snapshot", snapshot(620, "fresh", "run-1", "RUNNING", "REAL", "REAL"), 300));
    QVERIFY(model.dashboard().value("graph_rpm_target_500ms").toArray().last().toArray().at(0).isNull());
    model.clearStream();
    QVERIFY(model.dashboard().value("graph_rpm_target_500ms").toArray().isEmpty());
}

void TcpDashboardCheck::verdictSurvivesEventHistoryLimit()
{
    ObservedState model;
    QVERIFY(model.receive("snapshot", snapshot(100), 0));
    QVERIFY(model.receive("event", verdictEvent("first-verdict", "run-1"), 100));
    QVERIFY(model.receive("snapshot", snapshot(100, "fresh", "run-1", "PASS"), 200));
    QCOMPARE(model.dashboard().value("latency_ms").toInt(-1), 0);

    for (int index = 0; index < 101; ++index) {
        QVERIFY(model.receive("event",
            { { "event_id", QStringLiteral("link-%1").arg(index) },
                { "category", "link" },
                { "code", "CAN_RX_OVERFLOW" } },
            index + 300));
    }
    QCOMPARE(model.dashboard().value("events").toArray().size(), 100);
    model.clearStream();
    QVERIFY(model.receive("snapshot", snapshot(100, "fresh", "run-1", "PASS"), 450));
    QVERIFY(!model.receive("event", verdictEvent("first-verdict", "run-1"), 451));
    QCOMPARE(model.dashboard().value("latency_ms").toInt(-1), 0);
    QVERIFY(model.dashboard().value("reason").toString().contains("증거 저장됨"));

    QVERIFY(model.receive("snapshot", snapshot(200, "fresh", "run-2"), 500));
    QCOMPARE(model.dashboard().value("test").toString(), QString("RUNNING"));
    QVERIFY(model.dashboard().value("latency_ms").isNull());

    model.expireSnapshot();
    QVERIFY(model.receive("event", verdictEvent("second-verdict", "run-2", "FAIL"), 600));
    QVERIFY(model.dashboard().value("latency_ms").isNull());
    QVERIFY(model.receive("snapshot", snapshot(200, "fresh", "run-2", "RUNNING"), 700));
    QCOMPARE(model.dashboard().value("test").toString(), QString("FAIL"));
    QCOMPARE(model.dashboard().value("latency_ms").toInt(-1), 0);
}

void TcpDashboardCheck::armCommandAndBackendState()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort(), TcpObserver::Profile::ArmMock);
    window.show();
    auto* arm = window.findChild<QPushButton*>("primary");
    auto* command = window.findChild<QLabel*>("command");
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    peer->write(hello());
    QTest::qWait(120);
    QCOMPARE(peer->bytesAvailable(), 0);
    QVERIFY(!arm->isEnabled());
    peer->write(packet("snapshot", 1, controlSnapshot("TEST", "STOPPED", false)));
    ControlMessages wire;
    QTRY_VERIFY((wire.read(peer), wire.heartbeats.size() >= 2));
    QCOMPARE(wire.heartbeats.at(0).toObject().value("stream_id").toString(), QString("first"));
    QVERIFY(wire.requests.isEmpty());
    QVERIFY(!arm->isEnabled());

    peer->write(packet("snapshot", 2, controlSnapshot()));
    QTRY_VERIFY(arm->isEnabled());
    QVERIFY(!window.findChild<QPushButton*>("stop")->isEnabled());
    QVERIFY(!window.findChild<QPushButton*>("reset")->isEnabled());
    arm->click();
    arm->click();
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 1));
    const auto req = wire.requests.at(0).toObject();
    const QString id = req.value("request_id").toString();
    QVERIFY(!QUuid::fromString(id).isNull());
    QCOMPARE(req.value("stream_id").toString(), QString("first"));
    QCOMPARE(req.value("opcode").toString(), QString("ARM_TEST"));
    QCOMPARE(req.value("argument").toInt(-1), 0);
    peer->write(packet("control_result", 3, { { "request_id", "wrong" }, { "status", "COMPLETED" } }) + packet("control_result", 4, { { "request_id", id }, { "status", "ACCEPTED" } }));
    QTRY_VERIFY(command->toolTip().contains("수락 · 완료 대기"));
    QCOMPARE(label(window, "motorState"), QString("STOPPED"));
    QVERIFY(!arm->isEnabled());
    peer->write(packet("control_result", 5, { { "request_id", id }, { "status", "COMPLETED" }, { "reason", "OK" } }));
    QTRY_VERIFY(command->toolTip().contains("처리 완료"));
    QCOMPARE(label(window, "motorState"), QString("STOPPED"));
    QVERIFY(!arm->isEnabled());
    peer->write(packet("snapshot", 6, controlSnapshot("TEST", "TEST_ARMED")));
    QTRY_VERIFY(label(window, "motorState").contains("TEST_ARMED"));
    QCOMPARE(label(window, "testFlow"), QStringLiteral("목업 시험 준비 완료"));
    peer->write(packet("snapshot", 7, controlSnapshot("TEST", "TEST_ACTIVE")));
    QTRY_COMPARE(label(window, "testFlow"), QStringLiteral("시험 진행 중"));
    peer->write(packet("snapshot", 8, snapshot(0, "fresh", "run-1", "RUNNING")) + packet("event", 9, verdictEvent("pass", "run-1")));
    QTRY_VERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(label(window, "motorState").contains("FAULT"));
    wire.read(peer);
    QCOMPARE(wire.requests.size(), 1);
}

void TcpDashboardCheck::fpgaBatchProgress()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.resize(1000, 600);
    window.observeTcp("127.0.0.1", server.serverPort(), TcpObserver::Profile::PowerOffTest);
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    auto* flow = window.findChild<QLabel*>("testFlow");
    const auto live = [](const QString& type, int seq, const QJsonObject& data) {
        return packet(type, seq, data, "first", "live");
    };
    const auto run = [](const QString& motor, const QString& id, int scenario, const QString& status) {
        auto data = controlSnapshot("TEST", motor);
        data.insert("test", QJsonObject { { "run_id", id }, { "scenario_id", scenario }, { "status", status } });
        return data;
    };
    const auto result = [](const QString& id, int scenario, const QString& status) {
        auto data = verdictEvent(id, id, status);
        auto context = data.value("context").toObject();
        context.insert("scenario_id", scenario);
        data.insert("context", context);
        return data;
    };

    auto withoutFpga = controlSnapshot();
    auto services = withoutFpga.value("services").toObject();
    services.insert("fpga", "OFFLINE");
    withoutFpga.insert("services", services);
    peer->write(hello("first", "live", { "diagnostics", "can_control" }) + live("snapshot", 1, withoutFpga));
    QTRY_COMPARE(flow->text(), QStringLiteral("FPGA UART 연결 확인"));
    QCOMPARE(flow->property("tone").toString(), QString("attention"));

    peer->write(live("service", 2, { { "name", "fpga" }, { "status", "DEGRADED" }, { "reason", "STATUS_TIMEOUT" } }));
    QTRY_COMPARE(flow->text(), QStringLiteral("FPGA UART 상태 확인"));
    peer->write(live("snapshot", 3, controlSnapshot()));
    QTRY_COMPARE(flow->text(), QStringLiteral("새 배치는 Basys3 BTNL부터"));
    QVERIFY(flow->fontMetrics().horizontalAdvance(flow->text()) <= flow->contentsRect().width());
    peer->write(live("snapshot", 4, controlSnapshot("TEST", "TEST_ARMED")));
    QTRY_COMPARE(flow->text(), QStringLiteral("새 READY 상승 필요"));
    QCOMPARE(label(window, "verdict"), QStringLiteral("FPGA 시작 대기"));

    peer->write(live("snapshot", 5, run("TEST_ACTIVE", "normal-run", 1, "RUNNING")) + live("event", 6, result("normal-run", 1, "PASS")));
    QTRY_VERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(label(window, "scenario").endsWith("NORMAL"));
    peer->write(live("snapshot", 7, run("TEST_ARMED", "normal-run", 1, "PASS")));
    QTRY_COMPARE(label(window, "scenario"), QStringLiteral("직전 시나리오   NORMAL"));
    QCOMPARE(flow->text(), QStringLiteral("새 READY 상승 필요"));

    peer->write(live("snapshot", 8, run("TEST_ACTIVE", "no-edge-run", 2, "RUNNING")));
    QTRY_COMPARE(label(window, "scenario"), QStringLiteral("시나리오   NO_EDGE"));
    QCOMPARE(label(window, "verdict"), QStringLiteral("시험 진행 중"));
    peer->write(live("event", 9, result("no-edge-run", 2, "PASS")) + live("snapshot", 10, run("FAULT", "no-edge-run", 2, "PASS")));
    QTRY_VERIFY(label(window, "motorState").contains("FAULT"));
    QVERIFY(label(window, "verdict").contains("PASS"));

    peer->write(live("snapshot", 11, run("TEST_ACTIVE", "gap-run", 3, "RUNNING")) + live("event", 12, result("gap-run", 3, "ABORTED")));
    QTRY_COMPARE(label(window, "verdict"), QStringLiteral("시험 중단"));
    QCOMPARE(label(window, "scenario"), QStringLiteral("시나리오   GAP_500"));
    QVERIFY(window.findChild<QLabel*>("event0_2")->toolTip().startsWith("GAP_500 · ABORTED"));
    QVERIFY(window.findChild<QLabel*>("event1_2")->toolTip().startsWith("NO_EDGE · PASS"));
    QVERIFY(window.findChild<QLabel*>("event2_2")->toolTip().startsWith("NORMAL · PASS"));

    ControlMessages wire;
    wire.read(peer);
    QVERIFY(wire.requests.isEmpty());
}

void TcpDashboardCheck::liveMeasurementTextFits()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.resize(1000, 600);
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    auto data = snapshot(-32767, "fresh", "run-1", "RUNNING", "REAL", "REAL");
    auto motor = data.value("motor").toObject();
    auto sample = motor.value("sample").toObject();
    sample.insert("target_rpm", 32767);
    sample.insert("current_ma", 32767);
    sample.insert("bus_mv", 65534);
    motor.insert("sample", sample);
    data.insert("motor", motor);
    peer->write(hello() + packet("snapshot", 1, data));

    QTRY_COMPARE(label(window, "metric0"), QString("-32767"));
    auto* plot = window.findChild<QWidget*>("rpmPlot");
    const auto pixels = plot->grab();
    const QImage graph = pixels.toImage();
    const qreal scale = pixels.devicePixelRatio();
    bool hasIsolatedPoint = false;
    for (int x = graph.width() - qRound(14 * scale); x < graph.width() - qRound(6 * scale); ++x) {
        for (int y = qRound(48 * scale); y < graph.height() - qRound(36 * scale); ++y) {
            const QColor pixel(graph.pixelColor(x, y));
            hasIsolatedPoint |= pixel.green() >= 200 && pixel.blue() >= 165 && pixel.red() <= 110;
        }
    }
    QVERIFY(hasIsolatedPoint);
    auto* scroll = window.findChild<QScrollArea*>("scrollArea");
    QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    for (const char* name : { "metric0", "metric1", "metric2", "metric3" }) {
        const auto* metric = window.findChild<QLabel*>(name);
        const int width = metric->fontMetrics().horizontalAdvance(metric->text());
        QVERIFY2(width <= metric->contentsRect().width(),
            qPrintable(QStringLiteral("%1 needs %2 px but has %3 px")
                    .arg(metric->text())
                    .arg(width)
                    .arg(metric->contentsRect().width())));
    }
    const auto captureDir = qEnvironmentVariable("CAN_DO_LIVE_CAPTURE_DIR");
    if (!captureDir.isEmpty()) {
        QVERIFY(QDir().mkpath(captureDir));
        QVERIFY(window.grab().save(QDir(captureDir).filePath("real-rpm-boundary-1000x600.png")));
    }
}

void TcpDashboardCheck::liveControlsFitCompactView()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.resize(1000, 600);
    window.observeTcp("127.0.0.1", server.serverPort(), TcpObserver::Profile::VirtualCan);
    window.show();
    auto* scroll = window.findChild<QScrollArea*>("scrollArea");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* arm = window.findChild<QPushButton*>("primary");
    auto* command = window.findChild<QLabel*>("command");
    auto* details = window.findChild<QPushButton*>("commandDetails");
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    peer->write(hello() + packet("snapshot", 1, controlSnapshot()));
    QTRY_VERIFY(arm->isEnabled());
    const auto stopRect = QRect(stop->mapTo(scroll->viewport(), QPoint()), stop->size());
    arm->click();
    ControlMessages wire;
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 1));
    const auto id = wire.requests.at(0).toObject().value("request_id");
    const QString longReason = QStringLiteral("BACKEND_DIAGNOSTIC_DETAIL_").repeated(5);
    peer->write(
        packet("control_result", 2, { { "request_id", id }, { "status", "COMPLETED" }, { "reason", longReason } }) + packet("snapshot", 3, controlSnapshot("TEST", "TEST_ARMED")));
    QTRY_VERIFY(details->isVisible());
    const auto captureDir = qEnvironmentVariable("CAN_DO_LIVE_CAPTURE_DIR");
    if (!captureDir.isEmpty()) {
        QVERIFY(QDir().mkpath(captureDir));
        QVERIFY(window.grab().save(QDir(captureDir).filePath("test-armed-1000x600.png")));
    }

    QVERIFY(scroll->viewport()->rect().contains(stopRect));
    QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(QRect(stop->mapTo(scroll->viewport(), QPoint()), stop->size()), stopRect);
    auto* flow = window.findChild<QLabel*>("testFlow");
    QVERIFY(flow);
    QCOMPARE(flow->text(), QStringLiteral("목업 시험 준비 완료"));
    QCOMPARE(label(window, "verdict"), QStringLiteral("시험 준비 확인"));
    QVERIFY(flow->fontMetrics().horizontalAdvance(flow->text()) <= flow->contentsRect().width());
    QVERIFY(command->text().contains("처리 완료"));
    for (const auto size : { QSize(1280, 720), QSize(1440, 900), QSize(1000, 600) }) {
        window.resize(size);
        QCoreApplication::processEvents();
        QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
        QVERIFY(scroll->viewport()->rect().contains(
            QRect(stop->mapTo(scroll->viewport(), QPoint()), stop->size())));
        QCOMPARE(stop->height(), 44);
    }
    peer->write(packet("snapshot", 4, controlSnapshot("TEST", "TEST_ARMED")));

    bool blockedByDialog = false;
    QTimer::singleShot(50, &window, [&] {
        if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            blockedByDialog = true;
            modal->close();
        }
    });
    details->click();
    QVERIFY(!blockedByDialog);
    auto* dialog = window.findChild<QDialog*>("commandDetailsDialog");
    QVERIFY(dialog && dialog->isVisible() && !dialog->isModal());
    QVERIFY(dialog->findChild<QTextEdit*>("commandFullText")->toPlainText().contains(longReason));
    const auto stopOnScreen = QRect(stop->mapToGlobal(QPoint()), stop->size());
    QVERIFY(!dialog->frameGeometry().intersects(stopOnScreen));
    QVERIFY(stop->isEnabled());
    QTest::mouseClick(stop, Qt::LeftButton);
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 2));
    QCOMPARE(wire.requests.at(1).toObject().value("opcode").toString(), QString("STOP"));

    dialog->close();
    const QString eventReason = QStringLiteral("시험 시작 시각과 마지막 응답을 확인합니다. ").repeated(10);
    peer->write(packet("event", 5,
        { { "event_id", "long-status" },
            { "category", "service" },
            { "code", "STATUS" },
            { "context", QJsonObject { { "reason", eventReason } } } }));
    QTRY_VERIFY(window.findChild<QLabel*>("event0_2")->toolTip().contains(eventReason));
    QTimer::singleShot(50, &window, [&] {
        if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            blockedByDialog = true;
            modal->close();
        }
    });
    window.findChild<QPushButton*>("moreEvents")->click();
    QVERIFY(!blockedByDialog);
    auto* history = window.findChild<QDialog*>("eventHistoryDialog");
    QVERIFY(history && history->isVisible() && !history->isModal());
    QVERIFY(!history->frameGeometry().intersects(stopOnScreen));
    auto* table = history->findChild<QTableWidget*>("eventHistory");
    QVERIFY(table && table->rowCount() > 0);
    QCoreApplication::processEvents();
    const int initialRowHeight = table->rowHeight(0);
    QVERIFY(initialRowHeight > table->fontMetrics().height());
    history->resize(460, 320);
    QTRY_VERIFY(table->rowHeight(0) > initialRowHeight);
    history->resize(560, 320);
    QTRY_COMPARE(table->rowHeight(0), initialRowHeight);
}

void TcpDashboardCheck::invalidRpmDoesNotStart()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort(), TcpObserver::Profile::VirtualCan);
    window.show();
    auto* primary = window.findChild<QPushButton*>("primary");
    auto* rpm = window.findChild<QSpinBox*>("rpmInput");
    auto* editor = rpm->findChild<QLineEdit*>();
    QVERIFY(editor);
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    peer->write(hello() + packet("snapshot", 1, controlSnapshot("REAL")));
    QTRY_VERIFY(primary->isEnabled());
    editor->setFocus();
    rpm->selectAll();
    QTest::keyClick(editor, Qt::Key_Backspace);
    QVERIFY(!rpm->hasAcceptableInput());
    QVERIFY(!primary->isEnabled());
    QVERIFY(rpm->property("invalidInput").toBool());
    QVERIFY(label(window, "testFlow").contains("1–32767"));
    QTest::mouseClick(primary, Qt::LeftButton);
    ControlMessages wire;
    QTest::qWait(60);
    wire.read(peer);
    QVERIFY(wire.requests.isEmpty());

    editor->setFocus();
    rpm->selectAll();
    QTest::keyClicks(editor, "725");
    QTRY_VERIFY(primary->isEnabled());
    QVERIFY(!rpm->property("invalidInput").toBool());
    QTest::mouseClick(primary, Qt::LeftButton);
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 1));
    QCOMPARE(wire.requests.at(0).toObject().value("argument").toInt(), 725);
}

void TcpDashboardCheck::virtualStartStopAndReconnect()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort(), TcpObserver::Profile::VirtualCan);
    window.show();
    auto* start = window.findChild<QPushButton*>("primary");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* command = window.findChild<QLabel*>("command");
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    auto guarded = controlSnapshot("REAL");
    auto op = guarded.value("operator").toObject();
    op.insert("estop_active", QJsonValue());
    guarded.insert("operator", op);
    peer->write(hello() + packet("snapshot", 1, guarded));
    QTRY_VERIFY(stop->isEnabled());
    QVERIFY(!start->isEnabled());
    peer->write(packet("snapshot", 2, controlSnapshot("REAL")));
    QTRY_VERIFY(start->isEnabled());
    window.findChild<QSpinBox*>("rpmInput")->setValue(725);
    start->click();
    QVERIFY(stop->isEnabled());
    stop->click();
    QVERIFY(!stop->isEnabled());

    ControlMessages wire;
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 2));
    const auto startReq = wire.requests.at(0).toObject();
    const auto stopReq = wire.requests.at(1).toObject();
    QCOMPARE(startReq.value("opcode").toString(), QString("START_REAL"));
    QCOMPARE(startReq.value("argument").toInt(), 725);
    QCOMPARE(stopReq.value("opcode").toString(), QString("STOP"));
    QVERIFY(startReq.value("request_id") != stopReq.value("request_id"));
    peer->write(packet("control_result", 3,
        { { "request_id", stopReq.value("request_id") },
            { "status", "UNKNOWN_OUTCOME" },
            { "reason", "STOP_INHIBIT_ONLY" } }));
    QTRY_VERIFY(command->toolTip().contains("STOP_INHIBIT_ONLY"));
    QVERIFY(command->toolTip().contains("결과 미확인"));
    peer->write(
        packet("control_result", 4, { { "request_id", startReq.value("request_id") }, { "status", "FAILED" } }));
    auto ready = controlSnapshot("REAL");
    peer->write(packet("snapshot", 5, ready));
    QTRY_VERIFY(start->isEnabled());
    start->click();
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 3));
    QTRY_VERIFY_WITH_TIMEOUT(command->toolTip().contains("RESULT_TIMEOUT"), 3500);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QVERIFY(stop->isEnabled());
    wire.read(peer);
    QCOMPARE(wire.requests.size(), 3);

    peer->disconnectFromHost();
    QTRY_VERIFY(!stop->isEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    auto* replacement = server.nextPendingConnection();
    replacement->write(hello("second") + packet("snapshot", 1, ready, "second"));
    ControlMessages reconnected;
    QTRY_VERIFY((reconnected.read(replacement), reconnected.heartbeats.size() > 0));
    QVERIFY(reconnected.requests.isEmpty());
    QCOMPARE(reconnected.heartbeats.at(0).toObject().value("stream_id").toString(), QString("second"));
    QVERIFY(!command->toolTip().contains("START_REAL"));
}

void TcpDashboardCheck::stopConfirmationOrder()
{
    for (const int confirmationSequence : { 0, 4, 5 }) {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        TcpObserver observer("127.0.0.1", server.serverPort(), nullptr, TcpObserver::Profile::VirtualCan);
        observer.start();
        QTRY_VERIFY(server.hasPendingConnections());
        auto* peer = server.nextPendingConnection();
        peer->write(hello() + packet("snapshot", 1, controlSnapshot()));
        QTRY_VERIFY(observer.canRequest(TcpObserver::Command::Stop));
        observer.request(TcpObserver::Command::Stop);
        ControlMessages wire;
        QTRY_VERIFY((wire.read(peer), wire.requests.size() == 1));
        const auto id = wire.requests.first().toObject().value("request_id");
        const QJsonObject reply { { "request_id", id }, { "status", "REJECTED" }, { "reason", "BAD_EPOCH" } };
        QJsonObject confirmation { { "request_id", "unrelated" }, { "motor_epoch", 65538 }, { "stop_state", "STOPPED" } };
        peer->write(packet("stop_confirmation", 2, confirmation) + packet("snapshot", 3, controlSnapshot()));
        const int replySequence = confirmationSequence == 4 ? 5 : 4;
        if (confirmationSequence != 0)
            confirmation.insert("request_id", id);
        peer->write(confirmationSequence == 4 ? packet("stop_confirmation", 4, confirmation) : packet("control_result", 4, reply));
        QTRY_VERIFY(observer.commandStatus().contains(confirmationSequence == 4 ? "STOPPED" : "BAD_EPOCH"));
        peer->write(replySequence == 5 ? packet("control_result", 5, reply) : packet("stop_confirmation", 5, confirmation));
        if (confirmationSequence == 0) {
            QTRY_VERIFY_WITH_TIMEOUT(observer.commandStatus().contains("정지 상태 미확인"), 3000);
            QVERIFY(observer.commandStatus().contains("BAD_EPOCH"));
            continue;
        }
        QTRY_VERIFY(observer.commandStatus().contains("BAD_EPOCH") && observer.commandStatus().contains("STOPPED"));
    }
}

void TcpDashboardCheck::readOnlyOverridesProfile()
{
    using Profile = TcpObserver::Profile;
    struct Case {
        Profile profile;
        QString source;
        QJsonArray capabilities;
    };
    const QList<Case> cases { { Profile::VirtualCan, "replay", { } },
        { Profile::ArmMock, "mock", { "diagnostics_read_only" } },
        { Profile::PowerOffTest, "live", { "can_control", "replay" } },
        { Profile::VirtualCan, "live", { "can_control" } },
        { Profile::Observe, "mock", { } } };
    for (const auto& test : cases) {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        MainWindow window;
        window.observeTcp("127.0.0.1", server.serverPort(), test.profile);
        window.show();
        QTRY_VERIFY(server.hasPendingConnections());
        auto* peer = server.nextPendingConnection();
        peer->write(hello("first", test.source, test.capabilities) + packet("snapshot", 1, controlSnapshot("REAL"), "first", test.source));
        QTRY_COMPARE(label(window, "service0"), QStringLiteral("Jetson 연결"));
        for (const char* name : { "primary", "stop", "reset" }) {
            auto* button = window.findChild<QPushButton*>(name);
            QVERIFY(!button->isEnabled());
            button->click();
        }
        QTest::qWait(140);
        QCOMPARE(peer->bytesAvailable(), 0);
    }

    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort(), Profile::PowerOffTest);
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    peer->write(hello("first", "live", { "diagnostics", "can_control" }) + packet("snapshot", 1, controlSnapshot("REAL"), "first", "live"));
    QTRY_VERIFY(window.findChild<QPushButton*>("stop")->isEnabled());
    QVERIFY(label(window, "source").contains("전원 차단 시험 전용"));
    QVERIFY(!window.findChild<QPushButton*>("primary")->isEnabled());
    peer->write(packet("snapshot", 2, controlSnapshot(), "first", "live"));
    QTRY_VERIFY(window.findChild<QPushButton*>("primary")->isEnabled());
    peer->write(packet("snapshot", 3, controlSnapshot("TEST", "FAULT"), "first", "live"));
    QTRY_VERIFY(window.findChild<QPushButton*>("reset")->isEnabled());
    QVERIFY(!window.findChild<QPushButton*>("primary")->isEnabled());
    window.findChild<QPushButton*>("reset")->click();
    ControlMessages wire;
    QTRY_VERIFY((wire.read(peer), wire.requests.size() == 1));
    const auto reset = wire.requests.at(0).toObject();
    QCOMPARE(reset.value("opcode").toString(), QString("RESET"));
    QCOMPARE(reset.value("argument").toInt(-1), 0);
}

void TcpDashboardCheck::rejectsCommandBeforeExpiryTimerRuns()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    TcpObserver observer("127.0.0.1", server.serverPort(), nullptr, TcpObserver::Profile::VirtualCan);
    observer.start();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    peer->write(hello() + packet("snapshot", 1, controlSnapshot("REAL")));
    QTRY_VERIFY(observer.canRequest(TcpObserver::Command::StartReal));
    // Keep the event loop from delivering the snapshot timeout.
    QTest::qSleep(520);
    QCOMPARE(observer.state(), TcpObserver::State::Fresh);
    observer.request(TcpObserver::Command::StartReal, 300);
    QVERIFY(observer.commandStatus().isEmpty());
    QTRY_COMPARE(observer.state(), TcpObserver::State::Stale);
    ControlMessages wire;
    wire.read(peer);
    QVERIFY(wire.requests.isEmpty());
}

void TcpDashboardCheck::commandPreconditions_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("state");
    QTest::addColumn<QJsonValue>("emergency");
    QTest::addColumn<bool>("reset");
    QTest::addColumn<bool>("allowed");
    QTest::newRow("reset-unknown-mode")
        << QString("UNKNOWN") << QString("FAULT") << QJsonValue(false) << true << false;
    QTest::newRow("reset-known-mode")
        << QString("TEST") << QString("FAULT") << QJsonValue(false) << true << true;
    QTest::newRow("arm-unknown-estop")
        << QString("TEST") << QString("STOPPED") << QJsonValue() << false << true;
    QTest::newRow("arm-malformed-estop")
        << QString("TEST") << QString("STOPPED") << QJsonValue(QString("true")) << false << false;
    QTest::newRow("arm-missing-estop")
        << QString("TEST") << QString("STOPPED") << QJsonValue(QJsonValue::Undefined) << false << false;
    QTest::newRow("arm-active-estop")
        << QString("TEST") << QString("STOPPED") << QJsonValue(true) << false << false;
}

void TcpDashboardCheck::commandPreconditions()
{
    QFETCH(QString, mode);
    QFETCH(QString, state);
    QFETCH(QJsonValue, emergency);
    QFETCH(bool, reset);
    QFETCH(bool, allowed);
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    TcpObserver observer("127.0.0.1", server.serverPort(), nullptr, TcpObserver::Profile::VirtualCan);
    observer.start();
    QTRY_VERIFY(server.hasPendingConnections());
    auto* peer = server.nextPendingConnection();
    auto view = controlSnapshot(mode, state);
    auto op = view.value("operator").toObject();
    op.insert("estop_active", emergency);
    view.insert("operator", op);
    peer->write(hello() + packet("snapshot", 1, view));
    QTRY_COMPARE(observer.state(), TcpObserver::State::Fresh);
    const auto command = reset ? TcpObserver::Command::Reset : TcpObserver::Command::ArmTest;
    QCOMPARE(observer.canRequest(command), allowed);
    QVERIFY(observer.canRequest(TcpObserver::Command::Stop));
    if (!allowed) {
        observer.request(command);
        QVERIFY(observer.commandStatus().isEmpty());
        ControlMessages wire;
        QTRY_VERIFY((wire.read(peer), wire.heartbeats.size() >= 2));
        QVERIFY(wire.requests.isEmpty());
    }
}

void TcpDashboardCheck::backendInterop()
{
    bool valid = false;
    const auto port = qEnvironmentVariable("CAN_DO_TEST_PORT").toUShort(&valid);
    if (!valid || !port)
        QSKIP("Set CAN_DO_TEST_PORT to run against the Python backend.");
    MainWindow window;
    // A read-only backend must keep a control-profile client connected as an observer.
    window.observeTcp("127.0.0.1", port, TcpObserver::Profile::VirtualCan);
    window.show();
    QTRY_COMPARE_WITH_TIMEOUT(label(window, "service0"), QStringLiteral("Jetson 연결"), 10000);
    if (qEnvironmentVariableIsSet("CAN_DO_EXPECT_REPLAY"))
        QVERIFY(label(window, "source").contains("재생"));
    if (qEnvironmentVariableIsSet("CAN_DO_EXPECT_VERDICT")) {
        const auto verdict = qEnvironmentVariable("CAN_DO_EXPECT_VERDICT");
        QTRY_VERIFY_WITH_TIMEOUT(label(window, "verdict").contains(verdict), 12000);
        QTRY_VERIFY_WITH_TIMEOUT(label(window, "latency").contains("ms"), 4000);
        QVERIFY(!label(window, "latency").contains("—"));
        QVERIFY(window.findChild<QTextEdit*>("reason")->toPlainText().contains("증거 저장됨"));
    } else {
        QCOMPARE(label(window, "motorState"), QString("STOPPED"));
        QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    }
    QTest::qWait(750);
    QCOMPARE(label(window, "service0"), QStringLiteral("Jetson 연결"));
    QVERIFY(!window.findChild<QPushButton*>("primary")->isEnabled());
}

void TcpDashboardCheck::backendControlInterop()
{
    bool valid = false;
    const auto port = qEnvironmentVariable("CAN_DO_TEST_PORT").toUShort(&valid);
    if (!valid || !port)
        QSKIP("Set CAN_DO_TEST_PORT to run against a Python control mock.");
    const auto variant = qEnvironmentVariable("CAN_DO_TEST_CONTROL");
    const bool real = variant == "real";
    const bool basic = variant == "arm";
    const bool firmware = variant == "firmware";
    MainWindow window;
    window.observeTcp("127.0.0.1", port,
        firmware ? TcpObserver::Profile::PowerOffTest :
        basic ? TcpObserver::Profile::ArmMock : TcpObserver::Profile::VirtualCan);
    window.show();
    auto* primary = window.findChild<QPushButton*>("primary");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* command = window.findChild<QLabel*>("command");
    QTRY_VERIFY_WITH_TIMEOUT(primary->isEnabled(), 10000);
    QCOMPARE(stop->isEnabled(), !basic);
    primary->click();
    QTRY_VERIFY_WITH_TIMEOUT(command->toolTip().contains("처리 완료"), 4000);
    QTRY_VERIFY(label(window, "motorState").contains(real ? "RUNNING" : "TEST_ARMED"));
    if (firmware)
        QTRY_VERIFY(label(window, "motorState").contains("TEST_ACTIVE"));
    if (!basic) {
        stop->click();
        QTRY_VERIFY(command->toolTip().startsWith("STOP"));
        QTRY_VERIFY(label(window, "motorState").contains("STOPPED"));
        if (firmware)
            QTRY_VERIFY(command->toolTip().contains("BAD_EPOCH") && command->toolTip().contains("STOPPED"));
    }
}

void TcpDashboardCheck::noEdgeDemoInterop()
{
    bool valid = false;
    const auto port = qEnvironmentVariable("CAN_DO_TEST_PORT").toUShort(&valid);
    if (!valid || !port)
        QSKIP("Set CAN_DO_TEST_PORT to run against backend.tcp_no_edge_demo.");

    MainWindow window;
    window.observeTcp("127.0.0.1", port, TcpObserver::Profile::VirtualCan);
    window.resize(1440, 900);
    window.show();
    auto* prepare = window.findChild<QPushButton*>("primary");
    auto* reset = window.findChild<QPushButton*>("reset");
    auto* verdict = window.findChild<QLabel*>("verdict");
    const QString captureDir = qEnvironmentVariable("CAN_DO_TEST_CAPTURE_DIR");
    auto* plot = window.findChild<QWidget*>("rpmPlot");
    auto* scroll = window.findChild<QScrollArea*>("scrollArea");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* latest = window.findChild<QLabel*>("event0_2");

    QTRY_VERIFY_WITH_TIMEOUT(prepare->isEnabled(), 10000);
    QVERIFY(label(window, "source").contains(QStringLiteral("시뮬레이션")));
    QCOMPARE(label(window, "service0"), QStringLiteral("TCP 연결"));
    QCOMPARE(label(window, "service1"), QStringLiteral("모의 STM32 수신"));
    QCOMPARE(label(window, "service2"), QStringLiteral("모의 FPGA 정상"));
    const auto* motorLink = window.findChild<QLabel*>("service1");
    QVERIFY(motorLink->fontMetrics().horizontalAdvance(motorLink->text()) + 8 <= motorLink->contentsRect().width());

    prepare->click();
    QTRY_VERIFY(label(window, "motorState").contains("TEST_ACTIVE"));
    QTRY_VERIFY(stop->isEnabled());
    stop->click();
    QTRY_VERIFY(label(window, "motorState").contains("STOPPED"));
    QTRY_COMPARE(verdict->text(), QStringLiteral("시험 대기"));
    QTRY_VERIFY(latest->toolTip().isEmpty());

    QString previousRun;
    for (int take = 0; take < 3; ++take) {
        QTRY_VERIFY_WITH_TIMEOUT(prepare->isEnabled(), 10000);
        QCOMPARE(plot->accessibleName(), QStringLiteral("모의 엔코더 A/B 파형"));
        prepare->click();
        QTRY_VERIFY(label(window, "motorState").contains("TEST_ARMED"));
        const QString run = verdict->toolTip();
        QVERIFY(!run.isEmpty() && run != previousRun);
        QTRY_COMPARE(latest->toolTip(), QStringLiteral("시험 준비 완료"));
        QCOMPARE(window.findChild<QLabel*>("event0_0")->toolTip(), QStringLiteral("+0.0 s"));
        if (take == 0 && !captureDir.isEmpty())
            QVERIFY(window.grab().save(captureDir + "/qt-test-armed.png"));
        QTRY_VERIFY(label(window, "motorState").contains("TEST_ACTIVE"));
        QTRY_VERIFY_WITH_TIMEOUT(label(window, "motorState").contains("FAULT"), 8000);
        QTRY_VERIFY(label(window, "verdict").contains("PASS"));
        QTRY_VERIFY(latest->toolTip().contains("FEEDBACK_MISSING"));
        QVERIFY(window.findChild<QLabel*>("event0_0")->toolTip().startsWith("+8."));
        QVERIFY(window.findChild<QLabel*>("latency")->isHidden());
        QVERIFY(label(window, "scenario").contains("NO_EDGE"));
        QCOMPARE(verdict->toolTip(), run);
        if (take == 0) {
            QTest::qWait(150);
            if (!captureDir.isEmpty())
                QVERIFY(window.grab().save(captureDir + "/qt-no-edge-result.png"));
            window.resize(1000, 600);
            QTRY_VERIFY(window.findChild<QPushButton*>("moreEvents")->isVisible());
            QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
            if (!captureDir.isEmpty())
                QVERIFY(window.grab().save(captureDir + "/qt-compact-result.png"));
            window.resize(1440, 900);
        }
        QTRY_VERIFY(reset->isEnabled());
        reset->click();
        QTRY_VERIFY(label(window, "motorState").contains("STOPPED"));
        QTRY_COMPARE(verdict->text(), QStringLiteral("시험 대기"));
        QVERIFY(verdict->toolTip().isEmpty());
        QTRY_VERIFY(latest->toolTip().isEmpty());
        previousRun = run;
    }

    window.findChild<QPushButton*>("fullEvents")->click();
    auto* history = window.findChild<QTableWidget*>("eventHistory");
    QVERIFY(history);
    QVERIFY(history->item(0, 2)->text().contains("FEEDBACK_MISSING"));
}

void TcpDashboardCheck::realTestDemoInterop()
{
    bool valid = false;
    const auto port = qEnvironmentVariable("CAN_DO_REAL_TEST_PORT").toUShort(&valid);
    if (!valid || !port)
        QSKIP("Set CAN_DO_REAL_TEST_PORT and feed the Basys3 bridge REAL, TEST, then no UART data.");

    MainWindow window;
    window.observeTcp("127.0.0.1", port, TcpObserver::Profile::VirtualCan);
    window.resize(1440, 900);
    window.show();
    auto* scroll = window.findChild<QScrollArea*>("scrollArea");
    auto* plot = window.findChild<QWidget*>("rpmPlot");
    const QString captureDir = qEnvironmentVariable("CAN_DO_BOARD_CAPTURE_DIR");
    const auto capture = [&](const char* name) {
        return captureDir.isEmpty() || window.grab().save(captureDir + "/" + QString::fromLatin1(name) + ".png");
    };

    QTRY_VERIFY(label(window, "service1").contains("FPGA USB 수신"));
    QTRY_VERIFY(label(window, "source").contains("REAL"));
    QVERIFY(label(window, "source").contains("읽기 전용"));
    QCOMPARE(label(window, "boardStatus"), QStringLiteral("구동 신호 출력 중"));
    QVERIFY(label(window, "boardActionDetail").contains("최대 1초"));
    QVERIFY(window.findChild<QWidget*>("boardFooter")->isVisible());
    QVERIFY(!window.findChild<QWidget*>("events")->isVisible());
    QVERIFY(!window.findChild<QWidget*>("metric0")->isVisible());
    QVERIFY(!window.findChild<QWidget*>("primary")->isVisible());
    QCOMPARE(plot->accessibleName(), QStringLiteral("FPGA 엔코더 A/B 파형"));
    QVERIFY(plot->width() > window.width() - 100);
    QVERIFY(capture("real-driving"));

    window.resize(680, 480);
    QTRY_COMPARE(scroll->horizontalScrollBar()->maximum(), 0);
    QTRY_COMPARE(scroll->verticalScrollBar()->maximum(), 0);
    QTRY_COMPARE(label(window, "boardStatus"), QStringLiteral("구동 신호 정지"));
    QVERIFY(label(window, "boardStatusDetail").contains("마지막 구동 캡처"));
    QVERIFY(capture("real-held-compact"));

    QTRY_VERIFY(label(window, "source").contains("TEST"));
    QTRY_COMPARE(label(window, "boardStatus"), QStringLiteral("시험 대기"));
    QTRY_COMPARE(label(window, "boardAction"), QStringLiteral("BTNL을 눌러 시험 시작"));
    for (int trial = 0; trial < 2; ++trial) {
        QTRY_COMPARE(label(window, "boardAction"), QStringLiteral("A/B 정상 전이 중"));
        QCOMPARE(label(window, "boardStatus"), QStringLiteral("파형 재생 중"));
        if (trial == 0) {
            QTest::qWait(220);
            QVERIFY(capture("test-drawing"));
        }
        QTRY_COMPARE(label(window, "boardAction"), QStringLiteral("A/B 전이 중단"));
        QCOMPARE(label(window, "boardStatus"), QStringLiteral("파형 재생 중"));
        QTRY_COMPARE(label(window, "boardStatus"), QStringLiteral("파형 재생 완료"));
        QCOMPARE(label(window, "boardAction"), QStringLiteral("전이가 멈춘 파형 유지"));
        if (trial == 0) {
            QTest::qWait(120);
            QVERIFY(capture("test-completed"));
        }
    }
    QTRY_COMPARE(label(window, "service1"), QStringLiteral("FPGA USB 끊김"));
    QTRY_COMPARE(label(window, "boardStatus"), QStringLiteral("FPGA 수신 대기"));
    QVERIFY(capture("usb-waiting"));
    QTRY_COMPARE(label(window, "service1"), QStringLiteral("FPGA USB 수신"));
    QTRY_COMPARE(label(window, "boardStatus"), QStringLiteral("시험 대기"));
}

QTEST_MAIN(TcpDashboardCheck)
#include "tcp_dashboard_check.moc"
