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
        pen.setDashPattern({ 3, 2 });
        pen.setCapStyle(Qt::FlatCap);
    }
    return pen;
}
} // namespace

RpmPlot::RpmPlot(QWidget* parent)
    : QWidget(parent)
{
    setAccessibleName(tr("최근 30초 회전 속도 그래프"));
    waveformReveal.setDuration(100);
    connect(&waveformReveal, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        visibleProgress = value.toDouble();
        update();
    });
}

void RpmPlot::setSeries(const QJsonArray& values, const QString& source, bool scaleToValues)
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

void RpmPlot::setDemoWaveform(const QJsonObject& waveform)
{
    if (waveform == demoWaveform)
        return;
    const bool wasDemo = !demoWaveform.isEmpty();
    const bool wasBoard = demoWaveform.value("board").toBool();
    const bool board = waveform.value("board").toBool();
    const bool boardModeChanged = board && (!wasBoard || waveform.value("test") != demoWaveform.value("test"));
    if (boardModeChanged) {
        waveformReveal.stop();
        visibleProgress = 0;
    }
    demoWaveform = waveform;
    if (wasDemo != !waveform.isEmpty() || wasBoard != board) {
        setAccessibleName(board ? tr("FPGA 엔코더 A/B 파형")
            : waveform.isEmpty() ? tr("최근 30초 회전 속도 그래프") : tr("모의 엔코더 A/B 파형"));
    }
    const double progress = waveform.value("progress").toDouble();
    if (waveform.value("instant").toBool()) {
        waveformReveal.stop();
        visibleProgress = progress;
    } else if (waveform.value("points").toArray().isEmpty() || progress < visibleProgress) {
        waveformReveal.stop();
        visibleProgress = 0;
    } else if (waveformReveal.endValue().toDouble() != progress || visibleProgress == 0) {
        waveformReveal.stop();
        waveformReveal.setDuration(board ? 90 : 100);
        waveformReveal.setStartValue(visibleProgress);
        waveformReveal.setEndValue(progress);
        waveformReveal.start();
    }
    update();
}

void RpmPlot::drawDemoWaveform(QPainter& painter) const
{
    const bool board = demoWaveform.value("board").toBool();
    const bool test = demoWaveform.value("test").toBool();
    const bool real = demoWaveform.value("real").toBool();
    const int top = board ? 44 : 49;
    const QRectF plot(52, top, qMax(1, width() - (board ? 69 : 66)),
        qMax(1, height() - (board ? 82 : 83)));
    const auto points = demoWaveform.value("points").toArray();
    const int injection = qBound(1, demoWaveform.value("injection_index").toInt(20), 100);
    const int span = 2 * injection;
    const double reveal = qBound(0.0, visibleProgress, double(board ? qMin(span, int(points.size())) : span));
    const auto x = [&](double index) { return plot.left() + plot.width() * index / span; };
    const auto y = [&](int channel, int level) {
        return plot.top() + plot.height() * (0.35 + channel * 0.5 - level * 0.22);
    };
    painter.fillRect(plot, background);
    if (board) {
        auto axisFont = painter.font();
        axisFont.setPixelSize(14);
        painter.setFont(axisFont);
    }
    if (board && (test || real)) {
        const std::array<const char*, 5> captureTicks { "0", "0.8", "1.6", "2.4", "3.2" };
        for (int tick = 0; tick <= 4; ++tick) {
            const auto xPos = x(span * tick / 4);
            painter.setPen(grid);
            painter.drawLine(QPointF(xPos, plot.top()), QPointF(xPos, plot.bottom()));
            const QString value = test ? QString::number(tick) : QString::fromLatin1(captureTicks[tick]);
            const QString text = tick == 4 ? value + (test ? tr(" s") : tr(" ms")) : value;
            const QRectF tickLabel(tick == 4 ? xPos - 57 : xPos - 22, plot.bottom() + 5, tick == 4 ? 57 : 44, 22);
            painter.setPen(muted);
            painter.drawText(tickLabel, (tick == 4 ? Qt::AlignRight : Qt::AlignHCenter) | Qt::AlignVCenter, text);
        }
    }
    for (int channel = 0; channel < 2; ++channel) {
        painter.setPen(grid);
        for (int level = 0; level <= 1; ++level)
            painter.drawLine(QPointF(plot.left(), y(channel, level)), QPointF(plot.right(), y(channel, level)));
        const QColor color = channel == 0 ? measured : QColor("#B8E775");
        painter.setPen(color);
        const double labelY = board ? (y(channel, 0) + y(channel, 1)) / 2 - 11 : y(channel, 0) - 20;
        painter.drawText(QRectF(0, labelY, 42, 22), Qt::AlignRight | Qt::AlignVCenter,
            channel == 0 ? tr("A") : tr("B"));
        QPainterPath trace;
        for (int index = 0; index < int(points.size()) && index <= reveal; ++index) {
            const int level = qBound(0, points.at(index).toArray().at(channel).toInt(), 1);
            const double amplitude = y(channel, level);
            if (index == 0)
                trace.moveTo(x(0), amplitude);
            else {
                trace.lineTo(x(index), trace.currentPosition().y());
                trace.lineTo(x(index), amplitude);
            }
        }
        if (!points.isEmpty())
            trace.lineTo(x(reveal), trace.currentPosition().y());
        painter.setPen(QPen(color, 2));
        painter.drawPath(trace);
    }
    if (demoWaveform.value("injected").toBool() && reveal >= injection) {
        painter.setPen(QPen(QColor("#FFCD83"), 1.5, Qt::DashLine));
        painter.drawLine(QPointF(x(injection), plot.top()), QPointF(x(injection), plot.bottom()));
        const double markerLabelY = board ? plot.top() - 23 : plot.top() + 4;
        painter.drawText(QRectF(x(injection) + 8, markerLabelY, 128, 20), tr("NO_EDGE 주입"));
    }
    painter.setPen(muted);
    if (board) {
        if (points.isEmpty())
            painter.drawText(plot, Qt::AlignCenter, tr("표시할 A/B 파형 대기 중"));
    } else {
        painter.drawText(QRectF(plot.left(), plot.bottom() + 4, plot.width(), 22),
            Qt::AlignLeft | Qt::AlignVCenter, demoWaveform.value("phase").toString());
    }
}

void RpmPlot::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont textFont = font();
    textFont.setPixelSize(12);
    painter.setFont(textFont);

    if (!demoWaveform.isEmpty()) {
        drawDemoWaveform(painter);
        return;
    }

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
        painter.drawText(QRectF(0, point(0, tick).y() - 9, 38, 18), Qt::AlignRight | Qt::AlignVCenter,
            QString::number(tick));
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
                const bool nextValid = index + 1 < series.size() && series.at(index + 1).toArray().at(channel).isDouble();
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
    painter.drawText(QRectF(plot.left(), plot.bottom() + 3, 80, 22), Qt::AlignVCenter, tr("−30초"));
    painter.drawText(QRectF(plot.right() - 80, plot.bottom() + 3, 80, 22), Qt::AlignRight | Qt::AlignVCenter,
        tr("현재"));

    const std::array<QString, 2> labels { sourceLabel, tr("목표 RPM") };
    int right = width() - 16;
    for (int channel = 1; channel >= 0; --channel) {
        const int textWidth = painter.fontMetrics().horizontalAdvance(labels[channel]);
        right -= textWidth;
        painter.setPen(muted);
        painter.drawText(QRect(right, 0, textWidth + 1, 28), Qt::AlignVCenter, labels[channel]);
        painter.setPen(seriesPen(channel));
        painter.drawLine(right - 36, 14, right - 8, 14);
        right -= 56;
    }
}
