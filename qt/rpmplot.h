#ifndef RPMPLOT_H
#define RPMPLOT_H

#include <QJsonArray>
#include <QWidget>

class RpmPlot : public QWidget
{
public:
    explicit RpmPlot(QWidget *parent = nullptr);
    void setSeries(const QJsonArray &values, const QString &source);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QJsonArray series;
    QString sourceLabel;
};

#endif // RPMPLOT_H
