#ifndef RPMPLOT_H
#define RPMPLOT_H

#include <QJsonArray>
#include <QJsonObject>
#include <QVariantAnimation>
#include <QWidget>

class QPainter;

class RpmPlot : public QWidget {
public:
    explicit RpmPlot(QWidget* parent = nullptr);
    void setSeries(const QJsonArray& values, const QString& source, bool scaleToValues);
    void setDemoWaveform(const QJsonObject& waveform);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void drawDemoWaveform(QPainter& painter) const;
    QJsonObject demoWaveform;
    QVariantAnimation waveformReveal;
    double visibleProgress = 0.0;
    QJsonArray series;
    QString sourceLabel;
    int tickStep = 100;
    int firstTick = 0;
    int lastTick = 400;
};

#endif // RPMPLOT_H
