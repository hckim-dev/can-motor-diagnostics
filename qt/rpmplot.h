#ifndef RPMPLOT_H
#define RPMPLOT_H

#include <QJsonArray>
#include <QWidget>

class RpmPlot : public QWidget
{
public:
    explicit RpmPlot(QWidget *parent = nullptr);
    void setSeries(const QJsonArray &values, const QString &source, bool scaleToValues);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QJsonArray series;
    QString sourceLabel;
    int tickStep = 100;
    int firstTick = 0;
    int lastTick = 400;
};

#endif // RPMPLOT_H
