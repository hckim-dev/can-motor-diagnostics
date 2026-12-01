#include "../mainwindow.h"
#include "../tcpobserver.h"

#include <QComboBox>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTest>
#include <QTextEdit>

namespace {
QByteArray packet(const QString &type, int sequence, const QJsonObject &data,
                  const QString &id = "first", const QString &source = "mock")
{
    return QJsonDocument(QJsonObject{{"schema", "can-do/1.1"}, {"type", type},
        {"stream_id", id}, {"stream_seq", sequence}, {"source", source},
        {"mono_ms", sequence * 100}, {"data", data}}).toJson(QJsonDocument::Compact) + '\n';
}

QByteArray hello(const QString &id = "first", const QString &source = "mock",
                 const QJsonArray &capabilities = {})
{
    return packet("hello", 0, {{"protocol", "2.1"}, {"capabilities", capabilities}}, id, source);
}

QJsonObject snapshot(int actualRpm, const QString &link = "fresh",
                     const QString &run = "run-1", const QString &status = "RUNNING",
                     const QString &mode = "TEST", const QString &sampleMode = "TEST")
{
    return {
        {"motor", QJsonObject{{"mode", mode}, {"state", "FAULT"}, {"link", link},
            {"fault_mask", 2}, {"sample", QJsonObject{{"actual_rpm", actualRpm},
                {"target_rpm", 300}, {"current_ma", QJsonValue()}, {"bus_mv", 12234},
                {"sample_mode", sampleMode}, {"synthetic", sampleMode == "TEST"}}}}},
        {"operator", QJsonObject{{"link", "fresh"}, {"estop_active", false}}},
        {"services", QJsonObject{{"fpga", "OK"}, {"can", "OK"}, {"log", "OK"}, {"ai", "DISABLED"}}},
        {"test", QJsonObject{{"run_id", run}, {"scenario_id", 2}, {"status", status}, {"reason", "대기"}}}
    };
}

QJsonObject verdictEvent(const QString &id, const QString &run, const QString &result = "PASS")
{
    return {{"event_id", id}, {"category", "test"}, {"code", result},
        {"context", QJsonObject{{"run_id", run}, {"result", result}, {"reason", "진단 근거"},
            {"timing_source", "fpga_gpio"}, {"latency_us", 0}, {"limit_us", 300000},
            {"evidence_saved", true}}}};
}

QJsonObject controlSnapshot(const QString &mode = "TEST", const QString &state = "STOPPED",
                            bool ready = true)
{
    auto view = snapshot(0, "fresh", "run-1", "IDLE", mode, mode);
    auto motor = view.value("motor").toObject();
    motor.insert("state", state);
    motor.insert("fault_mask", state == "FAULT" ? 2 : 0);
    view.insert("motor", motor);
    view.insert("operator", QJsonObject{{"link", ready ? "fresh" : "offline"},
        {"controls_ready", ready}, {"estop_active", false}});
    return view;
}

QString label(const MainWindow &window, const char *name)
{
    return window.findChild<QLabel *>(name)->text();
}
}

class TcpDashboardCheck : public QObject
{
    Q_OBJECT

private slots:
    void framesAndRecovery();
    void independentlyReportedFaultAndEstop();
    void frameLimitsAndValidation();
    void partialSamplesAndGraph();
    void verdictSurvivesEventHistoryLimit();
    void backendInterop();
};

void TcpDashboardCheck::framesAndRecovery()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto *peer = server.nextPendingConnection();
    QTRY_VERIFY(label(window, "service0").contains("상태 대기"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    for (const char *name : {"primary", "stop", "reset"})
        QVERIFY(!window.findChild<QPushButton *>(name)->isEnabled());
    QVERIFY(window.findChild<QComboBox *>("sceneSelector")->isHidden());

    const auto first = hello() + packet("snapshot", 1, snapshot(0));
    const auto split = first.indexOf(QByteArray("대기")) + 1;
    QVERIFY(split > 0);
    peer->write(first.left(split));
    QTest::qWait(40);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    peer->write(first.mid(split) +
        packet("event", 2, verdictEvent("unique", "run-1")) +
        packet("event", 3, verdictEvent("unique", "run-1", "FAIL")) +
        packet("event", 4, verdictEvent("previous", "older", "FAIL")) +
        packet("event", 5, {{"event_id", "link1"}, {"category", "link"}, {"code", "LINK_CHANGED"},
            {"context", QJsonObject{{"link", "motor"}, {"previous", "stale"}, {"current", "fresh"}}}}) +
        packet("event", 6, {{"event_id", "fault1"}, {"category", "fault"}, {"code", "MOTOR_FAULT_CHANGED"},
            {"context", QJsonObject{{"fault_mask", 2}}}}) +
        packet("service", 7, {{"name", "fpga"}, {"status", "DEGRADED"}, {"reason", "SEQ_GAP"}}));
    QTRY_VERIFY(label(window, "service2").contains("주의"));
    QCOMPARE(window.findChild<QLabel *>("service2")->toolTip(), QString("SEQ_GAP"));
    QCOMPARE(label(window, "metric0"), QString("0"));
    QCOMPARE(label(window, "metric2"), QStringLiteral("—"));
    QCOMPARE(label(window, "metric3"), QString("12.234"));
    QVERIFY(label(window, "rpmSource").contains("시험 신호 RPM"));
    QVERIFY(label(window, "motorState").contains("FAULT"));
    QVERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(label(window, "scenario").contains("2"));
    QVERIFY(label(window, "latency").contains("0 ms"));
    QVERIFY(!label(window, "latency").startsWith("FPGA 응답   —"));
    QVERIFY(window.findChild<QTextEdit *>("reason")->toPlainText().contains("증거 저장됨"));
    QCOMPARE(window.findChild<QLabel *>("event3_1")->toolTip(), QString("test"));
    QVERIFY(window.findChild<QLabel *>("event4_1")->toolTip().isEmpty());

    peer->write(packet("snapshot", 8, snapshot(610, "stale")));
    QTRY_VERIFY(label(window, "service1").contains("만료"));
    QVERIFY(!label(window, "service0").contains("만료"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    peer->write(packet("snapshot", 9, snapshot(-610, "fresh", "run-2", "RUNNING", "REAL", "REAL")));
    QTRY_COMPARE(label(window, "metric0"), QString("-610"));
    QVERIFY(label(window, "rpmSource").contains("실측 RPM"));
    QVERIFY(label(window, "verdict").contains("시험 진행 중"));
    QTest::qWait(300);
    peer->write(packet("service", 10, {{"name", "log"}, {"status", "DEGRADED"}}));
    QTRY_VERIFY(label(window, "service2").contains("정상"));
    QTRY_VERIFY_WITH_TIMEOUT(label(window, "service0").contains("상태 만료"), 300);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QCOMPARE(peer->bytesAvailable(), 0);
    auto recovered = snapshot(205);
    auto services = recovered.value("services").toObject();
    services.insert("log", "DEGRADED");
    recovered.insert("services", services);
    peer->write(packet("service", 11, {{"name", "log"}, {"status", "DEGRADED"}, {"reason", "RECORDING_DELAY"}}));
    QTest::qWait(30);
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    QVERIFY(window.findChild<QLabel *>("service3")->toolTip().isEmpty());
    peer->write(packet("snapshot", 12, recovered));
    QTRY_COMPARE(label(window, "metric0"), QString("205"));
    QCOMPARE(window.findChild<QLabel *>("service3")->toolTip(), QString("RECORDING_DELAY"));
    peer->disconnectFromHost();
    QTRY_VERIFY(label(window, "service0").contains("끊김"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));

    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    auto *replacement = server.nextPendingConnection();
    replacement->write(hello("second", "replay"));
    QTRY_VERIFY(label(window, "source").contains("재생"));
    QVERIFY(label(window, "service0").contains("상태 대기"));
    QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    auto replaySnapshot = recovered;
    const auto replayValues = snapshot(111, "fresh", "run-1", "PASS");
    replaySnapshot.insert("motor", replayValues.value("motor"));
    replaySnapshot.insert("test", replayValues.value("test"));
    replacement->write(packet("snapshot", 1, replaySnapshot, "second", "replay") +
        packet("event", 2, verdictEvent("unique", "run-1"), "second", "replay"));
    QTRY_COMPARE(label(window, "metric0"), QString("111"));
    QVERIFY(label(window, "verdict").contains("PASS"));
    QVERIFY(window.findChild<QLabel *>("event4_1")->toolTip().isEmpty());
    QCOMPARE(replacement->bytesAvailable(), 0);
    QVERIFY(window.findChild<QLabel *>("service3")->toolTip().isEmpty());
}

void TcpDashboardCheck::independentlyReportedFaultAndEstop()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    MainWindow window;
    window.observeTcp("127.0.0.1", server.serverPort());
    window.show();
    QTRY_VERIFY(server.hasPendingConnections());
    auto *peer = server.nextPendingConnection();

    auto noPermit = controlSnapshot("TEST", "STOPPED", false);
    noPermit.insert("operator", QJsonObject{{"link", "offline"}, {"estop_active", true},
        {"controls_ready", QJsonValue()}});
    peer->write(hello() + packet("snapshot", 1, noPermit));
    QTRY_COMPARE(label(window, "motorState"), QString("STOPPED"));
    QCOMPARE(label(window, "estop"), QStringLiteral("비상정지  작동"));

    auto stateExpired = snapshot(275, "stale");
    stateExpired.insert("operator", QJsonObject{{"link", "offline"}, {"estop_active", QJsonValue()}});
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
    const QList<QByteArray> rejectedFrames{
        oversized,
        QByteArray(16384, ' '),
        QByteArray(16384, ' ') + '\n',
        invalidUtf8,
        packet("event", 4, verdictEvent("old", "run-1"), "other"),
        packet("event", 2, verdictEvent("old", "run-1")),
        packet("snapshot", 3, {})
    };
    for (const auto &bad : rejectedFrames) {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        TcpObserver observer("127.0.0.1", server.serverPort());
        QSignalSpy packets(&observer, &TcpObserver::packetReceived);
        observer.start();
        QTRY_VERIFY(server.hasPendingConnections());
        auto *peer = server.nextPendingConnection();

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
        QVERIFY(model.receive("event", {{"event_id", QStringLiteral("link-%1").arg(index)},
            {"category", "link"}, {"code", "CAN_RX_OVERFLOW"}}, index + 300));
    }
    QCOMPARE(model.dashboard().value("events").toArray().size(), 100);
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

void TcpDashboardCheck::backendInterop()
{
    bool valid = false;
    const auto port = qEnvironmentVariable("CAN_DO_TEST_PORT").toUShort(&valid);
    if (!valid || !port)
        QSKIP("Set CAN_DO_TEST_PORT to run against the Python backend.");
    MainWindow window;
    window.observeTcp("127.0.0.1", port);
    window.show();
    QTRY_COMPARE_WITH_TIMEOUT(label(window, "service0"), QStringLiteral("Jetson 연결"), 10000);
    if (qEnvironmentVariableIsSet("CAN_DO_EXPECT_REPLAY"))
        QVERIFY(label(window, "source").contains("재생"));
    if (qEnvironmentVariableIsSet("CAN_DO_EXPECT_VERDICT")) {
        const auto verdict = qEnvironmentVariable("CAN_DO_EXPECT_VERDICT");
        QTRY_VERIFY_WITH_TIMEOUT(label(window, "verdict").contains(verdict), 12000);
        QTRY_VERIFY_WITH_TIMEOUT(label(window, "latency").contains("ms"), 4000);
        QVERIFY(!label(window, "latency").contains("—"));
        QVERIFY(window.findChild<QTextEdit *>("reason")->toPlainText().contains("증거 저장됨"));
    } else {
        QCOMPARE(label(window, "motorState"), QString("STOPPED"));
        QCOMPARE(label(window, "metric0"), QStringLiteral("—"));
    }
    QTest::qWait(750);
    QCOMPARE(label(window, "service0"), QStringLiteral("Jetson 연결"));
    QVERIFY(!window.findChild<QPushButton *>("primary")->isEnabled());
}

QTEST_MAIN(TcpDashboardCheck)
#include "tcp_dashboard_check.moc"
