#ifndef OBSERVEDSTATE_H
#define OBSERVEDSTATE_H

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

class ObservedState {
public:
    void clearStream();
    void expireSnapshot();
    bool receive(const QString& type, const QJsonObject& data, qint64 monoMs);
    QJsonObject dashboard() const;

private:
    void updateGraph(const QJsonObject& values);

    QJsonObject snapshot;
    QJsonObject services;
    QJsonObject serviceDetails;
    QJsonObject verdictContext;
    QString verdictEventId;
    QJsonValue motorMode;
    QSet<QString> seenEvents;
    QJsonArray events;

    QJsonArray graph;
    QElapsedTimer graphClock;
    qint64 graphSlot = -1;
    QString graphSource;
    bool graphMissing[2] { };
};

#endif // OBSERVEDSTATE_H
