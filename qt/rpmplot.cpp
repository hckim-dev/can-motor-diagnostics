#include "rpmplot.h"

#include <QJsonValue>
#include <QPainter>
#include <QPainterPath>
#include <array>

namespace {
const QColor background("#0F172A");
const QColor grid("#334155");
const QColor muted("#A8B5C7");
const QColor measured("#5EEAD4");

QPen seriesPen(int index)
{
    QPen pen(index == 0 ? measured : muted, 2);
    if (index == 1) {
        pen.setDashPattern({3, 2});
        pen.setCapStyle(Qt::FlatCap);
    }
    return pen;
}
}

RpmPlot::RpmPlot(QWidget *parent)
    : QWidget(parent)
{
    setAccessibleName(tr("최근 30초 회전 속도 그래프"));
}

void RpmPlot::setSeries(const QJsonArray &values, const QString &source, bool scaleToValues)
{
    series = values;
    sourceLabel = source;
    tickStep = 100;
    firstTick = 0;
    lastTick = 400;
    if (scaleToValues) {
        double maximum = 0;
        double minimum = 0;
        for (const auto row : series) {
            const auto values = row.toArray();
            maximum = qMax(maximum, qMax(values.at(0).toDouble(), values.at(1).toDouble()));
            minimum = qMin(minimum, qMin(values.at(0).toDouble(), values.at(1).toDouble()));
        }
        const int stepsAboveZero = minimum < 0 ? 2 : 4;
        const double limit = minimum < 0 ? qMax(maximum, -minimum) : maximum;
        while (limit > stepsAboveZero * tickStep && tickStep < 100000)
            tickStep *= 2;
        lastTick = stepsAboveZero * tickStep;
        if (minimum < 0)
            firstTick = -lastTick;
    }
    update();
}

void RpmPlot::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont textFont = font();
    textFont.setPixelSize(12);
    painter.setFont(textFont);

    const QRectF plot(44, 48, width() - 54, height() - 84);
    const int lastIndex = qMax(1, int(series.size()) - 1);
    const auto point = [&](int index, double value) {
        return QPointF(plot.left() + index * plot.width() / lastIndex,
                       plot.bottom() - (value - firstTick) * plot.height() / (lastTick - firstTick));
    };

    painter.fillRect(plot, background);
    for (int tick = firstTick; tick <= lastTick; tick += tickStep) {
        painter.setPen(grid);
        painter.drawLine(point(0, tick), point(lastIndex, tick));
        painter.setPen(muted);
        painter.drawText(QRectF(0, point(0, tick).y() - 9, 38, 18),
                         Qt::AlignRight | Qt::AlignVCenter, QString::number(tick));
    }

    painter.save();
    painter.setClipRect(plot.adjusted(-1, -1, 1, 1));
    for (int channel = 0; channel < 2; ++channel) {
        QPainterPath path;
        QPolygonF isolated;
        bool drawLine = false;
        for (qsizetype index = 0; index < series.size(); ++index) {
            const auto value = series.at(index).toArray().at(channel);
            if (!value.isDouble()) {
                drawLine = false;
                continue;
            }
            auto position = point(int(index), value.toDouble());
            if (drawLine) {
                path.lineTo(position);
            } else {
                path.moveTo(position);
                const bool nextValid = index + 1 < series.size() &&
                                       series.at(index + 1).toArray().at(channel).isDouble();
                if (!nextValid)
                    isolated.append(position);
            }
            drawLine = true;
        }
        auto pen = seriesPen(channel);
        painter.setPen(pen);
        painter.drawPath(path);
        if (!isolated.isEmpty()) {
            pen.setStyle(Qt::SolidLine);
            pen.setCapStyle(Qt::RoundCap);
            pen.setWidth(channel == 0 ? 4 : 3);
            painter.setPen(pen);
            painter.drawPoints(isolated);
        }
    }
    painter.restore();

    painter.setPen(muted);
    painter.drawText(QRectF(plot.left(), plot.bottom() + 3, 80, 22),
                     Qt::AlignVCenter, tr("−30초"));
    painter.drawText(QRectF(plot.right() - 80, plot.bottom() + 3, 80, 22),
                     Qt::AlignRight | Qt::AlignVCenter, tr("현재"));

    const std::array<QString, 2> labels{sourceLabel, tr("목표 RPM")};
    int right = width() - 16;
    for (int channel = 1; channel >= 0; --channel) {
        const int textWidth = painter.fontMetrics().horizontalAdvance(labels[channel]);
        right -= textWidth;
        painter.setPen(muted);
        painter.drawText(QRect(right, 0, textWidth + 1, 28),
                         Qt::AlignVCenter, labels[channel]);
        painter.setPen(seriesPen(channel));
        painter.drawLine(right - 36, 14, right - 8, 14);
        right -= 56;
    }
}
