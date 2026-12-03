#include "../mainwindow.h"

#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyleOptionSpinBox>
#include <QTableWidget>
#include <QTest>
#include <QTextEdit>
#include <QTimer>

class OfflineDashboardCheck : public QObject {
    Q_OBJECT

private slots:
    void statesAndDimensions();
    void localRequestsAndKeyboard();
    void longTextAndHistory();
};

void OfflineDashboardCheck::statesAndDimensions()
{
    MainWindow window;
    window.show();
    auto* dashboard = window.findChild<QWidget*>("dashboard");
    auto* result = window.findChild<QWidget*>("result");
    auto* events = window.findChild<QWidget*>("events");
    auto* selector = window.findChild<QComboBox*>("sceneSelector");
    auto* reason = window.findChild<QTextEdit*>("reason");
    auto* motor = window.findChild<QLabel*>("motorState");
    auto* verdict = window.findChild<QLabel*>("verdict");
    auto* scenario = window.findChild<QLabel*>("scenario");
    auto* latency = window.findChild<QLabel*>("latency");
    const QList<QPushButton*> buttons { window.findChild<QPushButton*>("primary"),
        window.findChild<QPushButton*>("stop"),
        window.findChild<QPushButton*>("reset") };
    QVERIFY(dashboard && result && events && selector && reason && motor && verdict && scenario && latency && buttons[0] && buttons[1] && buttons[2]);

    QFile fixture(":/offline/UI_samples.json");
    QVERIFY(fixture.open(QIODevice::ReadOnly));
    const auto samples = QJsonDocument::fromJson(fixture.readAll()).array();
    QCOMPARE(samples.size(), 13);
    QCOMPARE(selector->count(), samples.size());

    const QString captureDir = qEnvironmentVariable("CAN_DO_CAPTURE_DIR");
    if (!captureDir.isEmpty())
        QVERIFY(QDir().mkpath(captureDir));

    const QList<QSize> sizes { QSize(1440, 900), QSize(1280, 720), QSize(1280, 879), QSize(1280, 880) };
    for (const QSize size : sizes) {
        window.resize(size);
        QCoreApplication::processEvents();
        QCOMPARE(dashboard->size(), size);
        QCOMPARE(events->height(), size.height() < 880 ? 44 : 204);
        QVERIFY(result->height() >= 272);

        for (qsizetype index = 0; index < samples.size(); ++index) {
            const auto sample = samples.at(index).toObject();
            const QString id = sample.value("id").toString();
            const QByteArray context = QStringLiteral("%1 at %2x%3").arg(id).arg(size.width()).arg(size.height()).toUtf8();
            selector->setCurrentIndex(int(index));
            QCoreApplication::processEvents();
            QCOMPARE(selector->currentData().toString(), id);
            QCOMPARE(reason->toPlainText(), sample.value("reason").toString());
            QCOMPARE(reason->verticalScrollBar()->maximum(), 0);
            QVERIFY(motor->text().startsWith(sample.value("motor").toString()));
            QVERIFY(verdict->text().contains(sample.value("title").toString()));
            QVERIFY(scenario->text().endsWith(sample.value("scenario_id").toString(QStringLiteral("—"))));
            const auto ms = sample.value("latency_ms");
            QVERIFY(
                latency->text().contains(ms.isNull() ? QStringLiteral("—") : QString::number(ms.toInt())));
            const auto estop = window.findChild<QLabel*>("estop")->text();
            QVERIFY(estop.endsWith(sample.value("estop_active").isNull() ? QStringLiteral("미확인")
                                                                         : QStringLiteral("해제")));

            const auto buttonStates = sample.value("buttons").toArray();
            for (qsizetype button = 0; button < buttons.size(); ++button) {
                const auto expected = buttonStates.at(button).toArray();
                QCOMPARE(buttons.at(button)->text(), expected.at(0).toString());
                QCOMPARE(buttons.at(button)->isEnabled(), expected.at(1).toBool());
                QCOMPARE(buttons.at(button)->height(), 44);
            }
            QCOMPARE(buttons.at(1)->mapTo(dashboard, QPoint()).y(), 240);

            const QList<QByteArray> metricKeys { "current_rpm", "target_rpm", "current_ma", "bus_v" };
            for (qsizetype field = 0; field < metricKeys.size(); ++field) {
                const auto value = sample.value(QLatin1String(metricKeys.at(field)));
                const QString expected = value.isNull()
                    ? QStringLiteral("—")
                    : QString::number(value.toDouble(), 'f', field == 3 ? 1 : 0);
                const auto* metric = window.findChild<QLabel*>(QStringLiteral("metric%1").arg(field));
                QCOMPARE(metric->text(), expected);
            }

            for (auto* widget : dashboard->findChildren<QLabel*>()) {
                if (!widget->isVisible() || widget->text().isEmpty() || widget->wordWrap())
                    continue;
                const int renderedWidth = widget->fontMetrics().horizontalAdvance(widget->text());
                QVERIFY2(renderedWidth <= widget->contentsRect().width(),
                    qPrintable(QString::fromUtf8(context) + ": " + widget->text()));
                QVERIFY2(widget->fontMetrics().height() <= widget->contentsRect().height(),
                    context.constData());
                for (const QChar character : widget->text()) {
                    if (character.unicode() >= 0xac00 && character.unicode() <= 0xd7a3)
                        QVERIFY2(widget->fontMetrics().inFont(character), qPrintable(widget->text()));
                }
            }

            if (!captureDir.isEmpty() && (size.height() == 720 || size.height() == 900)) {
                const auto capture = dashboard->grab();
                const double expectedDpr = qEnvironmentVariable("QT_SCALE_FACTOR", "1").toDouble();
                QVERIFY(qAbs(capture.devicePixelRatio() - expectedDpr) < 0.01);
                const QString filename = QStringLiteral("%1-%2x%3.png").arg(id).arg(size.width()).arg(size.height());
                QVERIFY(capture.save(QDir(captureDir).filePath(filename)));
            }
        }
    }
    qInfo("Checked 52 state/size cases; scale=%g; font=%s", dashboard->devicePixelRatioF(),
        qPrintable(dashboard->font().family()));
}

void OfflineDashboardCheck::localRequestsAndKeyboard()
{
    MainWindow window;
    window.resize(1000, 600);
    window.show();
    window.activateWindow();
    auto* selector = window.findChild<QComboBox*>("sceneSelector");
    auto* primary = window.findChild<QPushButton*>("primary");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* reset = window.findChild<QPushButton*>("reset");
    auto* rpm = window.findChild<QSpinBox*>("rpmInput");
    auto* focusRing = window.findChild<QWidget*>("focusRing");
    auto* command = window.findChild<QLabel*>("command");
    auto* motor = window.findChild<QLabel*>("motorState");
    auto* target = window.findChild<QLabel*>("metric1");
    auto* scroll = window.findChild<QScrollArea*>("scrollArea");
    auto* reason = window.findChild<QTextEdit*>("reason");
    QVERIFY(selector && primary && stop && reset && rpm && focusRing && command && motor && target && scroll && reason);

    selector->setCurrentIndex(1);
    primary->setFocus(Qt::TabFocusReason);
    QTRY_COMPARE(QApplication::focusWidget(), primary);
    QTest::keyClick(primary, Qt::Key_Tab);
    QTRY_COMPARE(QApplication::focusWidget(), stop);
    QVERIFY(focusRing->isVisible());
    QRect stopInViewport(stop->mapTo(scroll->viewport(), QPoint()), stop->size());
    QVERIFY(scroll->viewport()->rect().contains(stopInViewport));

    primary->click();
    QVERIFY(command->text().contains(QStringLiteral("시험 준비 요청")));
    QCOMPARE(motor->text(), QStringLiteral("STOPPED"));
    QVERIFY(!primary->isEnabled());
    QVERIFY(stop->isEnabled());
    stop->click();
    QVERIFY(command->text().contains(QStringLiteral("정지 요청")));
    QVERIFY(!stop->isEnabled());

    for (const int index : { 9, 10, 11 }) {
        selector->setCurrentIndex(index);
        const QString initial = command->text();
        for (auto* button : { primary, stop, reset }) {
            QVERIFY(!button->isEnabled());
            button->click();
        }
        QCOMPARE(command->text(), initial);
    }

    selector->setCurrentIndex(9);
    const auto history = window.findChild<QWidget*>("rpmPlot")->grab().toImage();
    const auto hasMeasuredTrace = [&history](int startX, int endX) {
        for (int y = history.height() / 5; y < history.height() * 4 / 5; ++y) {
            for (int x = startX; x < endX; ++x) {
                const QColor pixel = history.pixelColor(x, y);
                if (pixel.red() < 155 && pixel.green() > 165 && pixel.green() > pixel.blue())
                    return true;
            }
        }
        return false;
    };
    QVERIFY(hasMeasuredTrace(history.width() / 5, history.width() / 2));
    QVERIFY(!hasMeasuredTrace(history.width() * 4 / 5, history.width() * 9 / 10));

    selector->setCurrentIndex(12);
    QStyleOptionSpinBox spinStyle;
    spinStyle.initFrom(rpm);
    spinStyle.stepEnabled = QAbstractSpinBox::StepUpEnabled | QAbstractSpinBox::StepDownEnabled;
    const int initialRpm = rpm->value();
    for (auto part : { QStyle::SC_SpinBoxUp, QStyle::SC_SpinBoxDown }) {
        const QRect hit = rpm->style()->subControlRect(QStyle::CC_SpinBox, &spinStyle, part, rpm);
        QVERIFY(!hit.isEmpty());
        QTest::mouseClick(rpm, Qt::LeftButton, Qt::NoModifier, hit.center());
        QCOMPARE(rpm->value(), part == QStyle::SC_SpinBoxUp ? initialRpm + 1 : initialRpm);
    }
    rpm->setValue(425);
    primary->click();
    QVERIFY(command->text().contains(QStringLiteral("425 RPM")));
    QCOMPARE(target->text(), QStringLiteral("0"));
    QVERIFY(stop->isEnabled());

    selector->setCurrentIndex(6);
    reason->setPlainText(QStringLiteral("긴 판정 사유를 검토합니다. ").repeated(80));
    QTRY_VERIFY(reason->verticalScrollBar()->maximum() > 0);
    reason->verticalScrollBar()->setValue(reason->verticalScrollBar()->maximum());
    QVERIFY(reason->verticalScrollBar()->value() > 0);
    QCOMPARE(stop->mapTo(window.findChild<QWidget*>("dashboard"), QPoint()).y(), 240);
    selector->setCurrentIndex(4);
    QCOMPARE(reason->verticalScrollBar()->value(), 0);
    QVERIFY(motor->text().contains(QStringLiteral("FAULT")));
    QVERIFY(window.findChild<QLabel*>("verdict")->text().contains(QStringLiteral("PASS")));
}

void OfflineDashboardCheck::longTextAndHistory()
{
    MainWindow window;
    window.resize(1280, 880);
    window.show();
    QCoreApplication::processEvents();
    auto* selector = window.findChild<QComboBox*>("sceneSelector");
    auto* command = window.findChild<QLabel*>("command");
    auto* details = window.findChild<QPushButton*>("commandDetails");
    auto* eventMessage = window.findChild<QLabel*>("event0_2");
    auto* eventButton = window.findChild<QPushButton*>("fullEvents");
    auto* stop = window.findChild<QPushButton*>("stop");
    auto* dashboard = window.findChild<QWidget*>("dashboard");
    QVERIFY(selector && command && details && eventMessage && eventButton && stop && dashboard);

    selector->setCurrentIndex(4);
    QVERIFY(!details->isVisible());
    QVERIFY(eventButton->isVisible());
    const auto shortEvent = eventMessage->toolTip();

    const auto longText = QStringLiteral("긴 한글 문구의 원문을 보존합니다. ").repeated(40);
    command->setToolTip(longText);
    eventMessage->setToolTip(longText);
    QCoreApplication::processEvents();
    QVERIFY(details->isVisible());
    QVERIFY(command->text().endsWith(QChar(0x2026)));
    QVERIFY(eventMessage->text().endsWith(QChar(0x2026)));
    QCOMPARE(stop->mapTo(dashboard, QPoint()).y(), 240);

    QString openedCommand;
    QTimer::singleShot(0, &window, [&] {
        for (auto* dialog : window.findChildren<QDialog*>()) {
            if (auto* text = dialog->findChild<QTextEdit*>("commandFullText"))
                openedCommand = text->toPlainText();
            dialog->accept();
        }
    });
    details->click();
    QCOMPARE(openedCommand, longText);

    QStringList headers;
    QString firstEvent;
    int rowCount = 0;
    bool metadataFits = true;
    QTimer::singleShot(0, &window, [&] {
        for (auto* dialog : window.findChildren<QDialog*>()) {
            if (auto* table = dialog->findChild<QTableWidget*>("eventHistory")) {
                for (int index = 0; index < table->columnCount(); ++index)
                    headers.append(table->horizontalHeaderItem(index)->text());
                rowCount = table->rowCount();
                const int textMargin = table->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, table) + 1;
                for (int row = 0; row < rowCount; ++row) {
                    for (int column : { 0, 1 }) {
                        const auto* item = table->item(row, column);
                        const int textWidth = table->fontMetrics().horizontalAdvance(item->text());
                        metadataFits &= table->visualItemRect(item).width() >= textWidth + 2 * textMargin;
                    }
                }
                if (const auto* item = table->item(0, 2))
                    firstEvent = item->text();
            }
            dialog->accept();
        }
    });
    eventButton->click();
    QCOMPARE(headers, (QStringList { QStringLiteral("시각"), QStringLiteral("분류"), QStringLiteral("내용") }));
    QCOMPARE(rowCount, 2);
    QVERIFY2(metadataFits, "Event time and category must fit inside their cells");
    QCOMPARE(firstEvent, shortEvent);

    selector->setCurrentIndex(0);
    QVERIFY(!details->isVisible());
    QVERIFY(!command->text().endsWith(QChar(0x2026)));
}

QTEST_MAIN(OfflineDashboardCheck)
#include "offline_dashboard_check.moc"
