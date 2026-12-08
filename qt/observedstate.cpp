#include "observedstate.h"

#include <QStringList>

namespace {
constexpr int graphIntervalMs = 500;
constexpr int graphPoints = 61;
constexpr int historyLimit = 100;
const QStringList serviceNames { QStringLiteral("can"), QStringLiteral("fpga"), QStringLiteral("log") };

QJsonValue millisecondValue(const QJsonValue& microseconds)
{
    return microseconds.isDouble() && microseconds.toDouble() >= 0
        ? QJsonValue(microseconds.toDouble() / 1000.0)
        : QJsonValue();
}

QString rpmSource(const QJsonObject& values)
{
    const auto mode = values.value("sample_mode");
    const auto synthetic = values.value("synthetic");
    if (mode == "TEST" || synthetic == true)
        return QStringLiteral("TEST");
    if (mode == "REAL" && synthetic == false)
        return QStringLiteral("REAL");
    return QStringLiteral("UNKNOWN");
}

QJsonObject freshValues(const QJsonObject& snapshot)
{
    const auto motor = snapshot.value("motor").toObject();
    return motor.value("link") == "fresh" ? motor.value("sample").toObject() : QJsonObject();
}

QString scenarioName(const QJsonValue& scenario)
{
    switch (scenario.toInt(-1)) {
    case 1:
        return QStringLiteral("NORMAL");
    case 2:
        return QStringLiteral("NO_EDGE");
    case 3:
        return QStringLiteral("GAP_500");
    default:
        return scenario.isDouble() ? QString::number(scenario.toDouble()) : scenario.toString();
    }
}

bool matchesVerdict(const QJsonObject& context, const QJsonObject& test)
{
    const QString result = context.value("result").toString();
    const bool terminal = result == "PASS" || result == "FAIL" || result == "ABORTED" || result == "INCONCLUSIVE";
    const QString runId = test.value("run_id").toString();
    const auto status = test.value("status");
    return terminal && !runId.isEmpty() && context.value("run_id") == runId && (status == "RUNNING" || status == result);
}
} // namespace

void ObservedState::clearStream()
{
    expireSnapshot();
    serviceDetails = { };
}

void ObservedState::expireSnapshot()
{
    snapshot = { };
    services = { };
    motorMode = { };
    graph = { };
    graphClock.invalidate();
    graphSlot = -1;
    graphSource.clear();
}

bool ObservedState::receive(const QString& type, const QJsonObject& data, qint64 monoMs)
{
    if (type == "snapshot") {
        snapshot = data;
        services = { };
        const auto snapshotServices = data.value("services").toObject();
        for (const auto& name : serviceNames) {
            const auto status = snapshotServices.value(name);
            if (status.isString())
                services.insert(name, status);
        }
        const auto test = data.value("test").toObject();
        if (!matchesVerdict(verdictContext, test)) {
            // A verdict can arrive just before a snapshot introduces its run.
            for (const auto entry : events) {
                const auto event = entry.toObject();
                const auto context = event.value("context").toObject();
                if (event.value("category") == "test" && matchesVerdict(context, test)) {
                    verdictContext = context;
                    verdictEventId = event.value("event_id").toString();
                    break;
                }
            }
        }
        const auto mode = data.value("motor").toObject().value("mode");
        if (mode != motorMode)
            graph = { };
        motorMode = mode;
        updateGraph(freshValues(snapshot));
        return true;
    }
    if (type == "service") {
        const QString name = data.value("name").toString();
        if (!serviceNames.contains(name) || !data.value("status").isString())
            return false;
        serviceDetails.insert(name, data);
        if (snapshot.isEmpty())
            return false;
        services.insert(name, data.value("status"));
        return true;
    }

    const QString id = data.value("event_id").toString();
    const QString category = data.value("category").toString();
    const QString code = data.value("code").toString();
    if (type != "event" || id.isEmpty() || category.isEmpty() || code.isEmpty()
        || seenEvents.contains(id) || id == verdictEventId)
        return false;
    seenEvents.insert(id);
    const auto context = data.value("context").toObject();
    if (category == "test" && matchesVerdict(context, snapshot.value("test").toObject())) {
        verdictContext = context;
        verdictEventId = id;
    }
    auto event = data;
    event.insert("mono_ms", monoMs);
    events.prepend(event);
    if (events.size() > historyLimit) {
        seenEvents.remove(events.last().toObject().value("event_id").toString());
        events.removeLast();
    }
    return true;
}

void ObservedState::updateGraph(const QJsonObject& values)
{
    const QString source = rpmSource(values);
    if (source != "UNKNOWN" && !graphSource.isEmpty() && graphSource != source) {
        graph = { };
        graphSlot = -1;
    }
    if (source != "UNKNOWN")
        graphSource = source;
    if (!graphClock.isValid())
        graphClock.start();

    const qint64 slot = graphClock.elapsed() / graphIntervalMs;
    if (graph.isEmpty() || slot != graphSlot)
        graphMissing[0] = graphMissing[1] = false;
    if (graph.isEmpty() || slot - graphSlot >= graphPoints) {
        graph = { };
        for (int index = 0; index < graphPoints; ++index)
            graph.append(QJsonValue());
        graphSlot = slot;
    }
    while (graphSlot < slot) {
        graph.removeFirst();
        graph.append(QJsonValue());
        ++graphSlot;
    }
    QJsonArray point;
    const char* channels[] { "actual_rpm", "target_rpm" };
    for (int channel = 0; channel < 2; ++channel) {
        const auto value = values.value(channels[channel]);
        graphMissing[channel] = graphMissing[channel] || source == "UNKNOWN" || !value.isDouble();
        point.append(graphMissing[channel] ? QJsonValue() : value);
    }
    graph.replace(graphPoints - 1, point);
}

QJsonObject ObservedState::dashboard() const
{
    const auto motor = snapshot.value("motor").toObject();
    const auto values = freshValues(snapshot);
    const auto op = snapshot.value("operator").toObject();
    const auto test = snapshot.value("test").toObject();
    QString status = test.value("status").toString(QStringLiteral("UNKNOWN"));
    const QString runId = test.value("run_id").toString();
    const auto scenario = test.value("scenario_id");
    QString reason = test.value("reason").toString();
    QJsonValue latency;
    QJsonValue limit;
    QJsonArray rows;
    QJsonArray demoRows;
    if (matchesVerdict(verdictContext, test)) {
        status = verdictContext.value("result").toString();
        reason = verdictContext.value("reason").toString(reason);
        if (verdictContext.value("timing_source") == "fpga_gpio") {
            latency = millisecondValue(verdictContext.value("latency_us"));
            limit = millisecondValue(verdictContext.value("limit_us"));
        }
        if (verdictContext.value("evidence_saved") == true)
            reason += (reason.isEmpty() ? QString() : QStringLiteral(" · ")) + QStringLiteral("증거 저장됨");
    }
    for (const auto entry : events) {
        const auto event = entry.toObject();
        const auto context = event.value("context").toObject();
        const QString code = event.value("code").toString();
        const QString category = event.value("category").toString();
        QString detail = context.value("reason").toString();
        if (code == "LINK_CHANGED") {
            detail = QStringLiteral("%1 %2 → %3")
                         .arg(context.value("link").toString(), context.value("previous").toString(),
                             context.value("current").toString());
        } else if (code == "MOTOR_FAULT_CHANGED" && context.value("fault_mask").isDouble()) {
            detail = QStringLiteral("0x%1").arg(context.value("fault_mask").toInteger(), 0, 16);
        }
        QString summary = code;
        if (category == "test") {
            const QString name = scenarioName(context.value("scenario_id"));
            if (!name.isEmpty())
                summary = name + QStringLiteral(" · ") + summary;
        }
        if (!detail.isEmpty())
            summary += QStringLiteral(" · ") + detail;
        rows.append(QJsonArray { QString::number(event.value("mono_ms").toDouble() / 1000, 'f', 3) + " s",
            category, summary });
        const auto elapsed = context.value("elapsed_ms");
        if (category == "모의 시험" && !runId.isEmpty() && context.value("run_id") == runId) {
            const QString time = elapsed.isDouble() && elapsed.toDouble() >= 0
                ? QStringLiteral("+%1 s").arg(elapsed.toDouble() / 1000, 0, 'f', 1)
                : QStringLiteral("—");
            demoRows.append(QJsonArray { time, category, summary });
        }
    }
    const auto fault = motor.value("fault_mask").toInteger(-1);
    const QString source = rpmSource(values);
    const auto voltage = values.value("bus_mv");
    QJsonObject serviceReasons;
    for (auto entry = serviceDetails.begin(); entry != serviceDetails.end(); ++entry) {
        const auto detail = entry.value().toObject();
        if (detail.value("status") == services.value(entry.key()))
            serviceReasons.insert(entry.key(), detail.value("reason"));
    }
    return { { "mode", motor.value("mode").toString(QStringLiteral("UNKNOWN")) },
        { "link", motor.value("link") },
        { "motor", motor.value("link") == "fresh" ? motor.value("state").toString(QStringLiteral("UNKNOWN")) : QStringLiteral("UNKNOWN") },
        { "fault_mask", fault < 0 ? QJsonValue() : QJsonValue(fault) },
        { "rpm_source", source },
        { "current_rpm", values.value("actual_rpm") },
        { "target_rpm", values.value("target_rpm") },
        { "current_ma", values.value("current_ma") },
        { "bus_v", voltage.isDouble() ? QJsonValue(voltage.toDouble() / 1000) : QJsonValue() },
        { "estop_active", op.value("estop_active") },
        { "test", status },
        { "run_id", runId },
        { "scenario_id", scenarioName(scenario) },
        { "reason", reason },
        { "latency_ms", latency },
        { "limit_ms", limit },
        { "services", services },
        { "service_reasons", serviceReasons },
        { "events", rows },
        { "demo_events", demoRows },
        { "demo_waveform", snapshot.value("demo_waveform") },
        { "graph_rpm_target_500ms", graph } };
}
