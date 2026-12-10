#include "mainwindow.h"
#include "rpmplot.h"
#include "ui_mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QItemDelegate>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyle>
#include <QTableWidget>
#include <QTextDocument>
#include <QTextEdit>
#include <QVBoxLayout>
#include <algorithm>

namespace {
constexpr int primaryButton = 0;
constexpr int stopButton = 1;
constexpr int resetButton = 2;
constexpr int expandedEventsAt = 880;
constexpr int liveDashboardMinWidth = 960;
const QString missingValue = QStringLiteral("—");

class FocusRing : public QWidget {
public:
    explicit FocusRing(QWidget* parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
        setObjectName(QStringLiteral("focusRing"));
        hide();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#5EEAD4"), 2));
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 9, 9);
        painter.setPen(QPen(QColor("#0F172A"), 1));
        painter.drawRoundedRect(QRectF(rect()).adjusted(2.5, 2.5, -2.5, -2.5), 8, 8);
    }
};

QLabel* makeLabel(QWidget* parent, const QString& name = { }, const QString& text = { }, const char* role = "",
    const char* tone = "")
{
    auto* widget = new QLabel(text, parent);
    widget->setObjectName(name);
    widget->setTextFormat(Qt::PlainText);
    widget->setProperty("role", QString::fromLatin1(role));
    widget->setProperty("tone", QString::fromLatin1(tone));
    return widget;
}

void setTone(QLabel* widget, const char* tone)
{
    const auto name = QString::fromLatin1(tone);
    if (widget->property("tone") == name)
        return;
    widget->setProperty("tone", name);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void setPreviewText(QLabel* widget, const QString& text)
{
    widget->setAccessibleName(text);
    widget->setToolTip(text);
}

void refreshPreviewText(QLabel* widget)
{
    auto lines = widget->toolTip().split('\n');
    for (auto& line : lines)
        line = widget->fontMetrics().elidedText(line, Qt::ElideRight, widget->contentsRect().width());
    widget->setText(lines.join('\n'));
}

QString numberText(const QJsonValue& value, int precision = 0)
{
    return value.isDouble() ? QString::number(value.toDouble(), 'f', precision) : missingValue;
}

QByteArray readResource(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        qFatal("Unable to read offline resource: %s", qPrintable(path));
    return file.readAll();
}
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    const QJsonDocument document = QJsonDocument::fromJson(readResource(QStringLiteral(":/offline/UI_samples.json")));
    if (!document.isArray() || document.array().isEmpty())
        qFatal("Missing offline dashboard samples.");
    samples = document.array();

    QFont dashboardFont = QApplication::font();
    const QStringList families = QFontDatabase::families();
    for (const auto& family :
        { QStringLiteral("Malgun Gothic"), QStringLiteral("맑은 고딕"), QStringLiteral("Noto Sans CJK KR") }) {
        if (families.contains(family, Qt::CaseInsensitive)) {
            dashboardFont.setFamily(family);
            break;
        }
    }
    dashboardFont.setPixelSize(14);
    setFont(dashboardFont);

    for (auto* card : { ui->header, ui->metrics, ui->graph, ui->controls, ui->result, ui->events }) {
        card->setProperty("card", true);
        card->setAttribute(Qt::WA_LayoutOnEntireRect);
    }

    setStyleSheet(QString::fromUtf8(readResource(QStringLiteral(":/offline/offline.qss"))));
    buildHeader();
    buildMetrics();
    buildControls();
    buildResult();
    buildEvents();
    buildBoardFooter();

    focusRing = new FocusRing(ui->dashboard);
    connect(qApp, &QApplication::focusChanged, this, &MainWindow::updateFocusRing);
    connect(ui->scrollArea->horizontalScrollBar(), &QScrollBar::valueChanged, this,
        &MainWindow::updateFocusRing);
    connect(ui->scrollArea->verticalScrollBar(), &QScrollBar::valueChanged, this,
        &MainWindow::updateFocusRing);
    ui->dashboard->installEventFilter(this);
    ui->scrollArea->viewport()->installEventFilter(this);
    connect(selector, &QComboBox::currentIndexChanged, this, &MainWindow::selectSample);
    const QSize available = screen()->availableGeometry().size();
    resize(QSize(1440, 900).boundedTo(available - QSize(16, 48)));
    selectSample(0);
}

void MainWindow::buildBoardFooter()
{
    boardFooter = new QWidget(ui->dashboard);
    boardFooter->setObjectName(QStringLiteral("boardFooter"));
    auto* row = new QHBoxLayout(boardFooter);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(16);

    const auto addCard = [this, row] {
        auto* card = new QFrame(boardFooter);
        card->setProperty("card", true);
        card->setAttribute(Qt::WA_LayoutOnEntireRect);
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 12, 18, 12);
        layout->setSpacing(4);
        row->addWidget(card, 1);
        return layout;
    };
    auto* status = addCard();
    boardStatusHeading = makeLabel(status->parentWidget(), { }, { }, "caption", "muted");
    boardStatus = makeLabel(status->parentWidget(), QStringLiteral("boardStatus"), { }, "boardState");
    boardStatusDetail = makeLabel(status->parentWidget(), QStringLiteral("boardStatusDetail"), { }, { }, "muted");
    for (auto* label : { boardStatusHeading, boardStatus, boardStatusDetail })
        status->addWidget(label);

    auto* action = addCard();
    boardActionHeading = makeLabel(action->parentWidget(), { }, { }, "caption", "muted");
    action->addWidget(boardActionHeading);
    boardAction = makeLabel(action->parentWidget(), QStringLiteral("boardAction"), { }, "boardAction");
    boardActionDetail = makeLabel(action->parentWidget(), QStringLiteral("boardActionDetail"), { }, { }, "muted");
    action->addWidget(boardAction);
    action->addWidget(boardActionDetail);

    ui->dashboardLayout->insertWidget(2, boardFooter);
    boardFooter->hide();
}

MainWindow::~MainWindow()
{
    delete tcpObserver;
    disconnect(qApp, nullptr, this, nullptr);
    disconnect(ui->scrollArea->horizontalScrollBar(), nullptr, this, nullptr);
    disconnect(ui->scrollArea->verticalScrollBar(), nullptr, this, nullptr);
    ui->dashboard->removeEventFilter(this);
    ui->scrollArea->viewport()->removeEventFilter(this);
    command->removeEventFilter(this);
    for (const auto& row : eventLabels)
        for (auto* cell : row)
            cell->removeEventFilter(this);
    delete ui;
}

void MainWindow::buildHeader()
{
    static const QHash<QString, QString> sceneNames = {
        { "01_real", tr("가상 모터 운전") }, { "02_ready", tr("시험 준비 전") },
        { "03_armed", tr("FPGA 시작 대기") }, { "04_active", tr("시험 진행 중") },
        { "05_pass", tr("피드백 유실 · 통과") }, { "06_fail", tr("응답 지연 · 실패") },
        { "07_inconclusive", tr("시간 근거 누락") }, { "08_aborted", tr("시험 중단") },
        { "09_stale", tr("MCU 수신 만료") }, { "10_lost", tr("Jetson 연결 끊김") },
        { "11_replay", tr("시험 기록 재생") }, { "12_reconnected", tr("첫 상태 수신 대기") },
        { "13_real_ready", tr("가상 모터 운전 전") }
    };
    ui->header->setFixedHeight(64);
    auto* layout = new QHBoxLayout(ui->header);
    layout->setContentsMargins(16, 0, 16, 0);
    layout->setSpacing(0);
    brandLabel = makeLabel(ui->header, { }, QStringLiteral("CAN DO"), "brand");
    brandLabel->setFixedWidth(114);
    layout->addWidget(brandLabel);
    replayCaption = makeLabel(ui->header, QStringLiteral("replayCaption"), tr("재생 당시"), "caption", "muted");
    replayCaption->setContentsMargins(0, 0, 12, 0);
    for (size_t index = 0; index < serviceLabels.size(); ++index) {
        if (index == 1)
            layout->addWidget(replayCaption);
        serviceLabels[index] = makeLabel(ui->header, QStringLiteral("service%1").arg(index), { }, "service");
        serviceLabels[index]->setFixedWidth(124);
        layout->addWidget(serviceLabels[index]);
    }
    sourceLabel = makeLabel(ui->header, QStringLiteral("source"), { }, { }, "muted");
    sourceLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(sourceLabel, 1);
    layout->addSpacing(16);
    selector = new QComboBox(ui->header);
    selector->setObjectName(QStringLiteral("sceneSelector"));
    selector->setAccessibleName(tr("예시 상태 선택"));
    selector->setFixedSize(208, 36);
    for (qsizetype index = 0; index < samples.size(); ++index) {
        const QString id = samples.at(index).toObject().value("id").toString();
        selector->addItem(sceneNames.value(id, id), id);
    }
    layout->addWidget(selector);
}

void MainWindow::buildMetrics()
{
    ui->metrics->setFixedHeight(136);
    auto* layout = new QVBoxLayout(ui->metrics);
    layout->setContentsMargins(16, 9, 16, 10);
    layout->setSpacing(0);

    auto* heading = new QHBoxLayout;
    heading->setSpacing(12);
    auto* title = makeLabel(ui->metrics, { }, tr("제어보드 상태"), "heading");
    title->setFixedHeight(35);
    heading->addWidget(title);
    motorState = makeLabel(ui->metrics, QStringLiteral("motorState"));
    heading->addWidget(motorState, 1);
    layout->addLayout(heading);

    const std::array<QString, 4> captions { tr("실측 RPM"), tr("목표 RPM"), tr("공급 전류"), tr("버스 전압") };
    const std::array<QString, 4> units { QStringLiteral("RPM"), QStringLiteral("RPM"), QStringLiteral("mA"),
        QStringLiteral("V") };
    auto* columns = new QHBoxLayout;
    columns->setSpacing(0);
    for (size_t index = 0; index < captions.size(); ++index) {
        auto* column = new QVBoxLayout;
        column->setSpacing(0);
        auto* caption = makeLabel(ui->metrics, { }, captions[index], { }, "muted");
        caption->setFixedHeight(24);
        column->addWidget(caption);
        if (index == 0) {
            rpmSource = caption;
            rpmSource->setObjectName(QStringLiteral("rpmSource"));
        }
        auto* measure = new QHBoxLayout;
        measure->setSpacing(5);
        auto* value = makeLabel(ui->metrics, QStringLiteral("metric%1").arg(index), { }, index == 0 ? "rpm" : "number");
        value->setFixedWidth(91);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        metricValues[index] = value;
        measure->addWidget(value);
        measure->addWidget(makeLabel(ui->metrics, { }, units[index], { }, "muted"));
        measure->addStretch();
        column->addLayout(measure, 1);
        columns->addLayout(column, 1);
    }
    layout->addLayout(columns, 1);

    auto* plotLayout = new QVBoxLayout(ui->graph);
    plotLayout->setContentsMargins(12, 15, 16, 12);
    rpmPlot = new RpmPlot(ui->graph);
    rpmPlot->setObjectName(QStringLiteral("rpmPlot"));
    plotLayout->addWidget(rpmPlot);
    plotTitle = makeLabel(ui->graph, { }, tr("회전 속도"), "heading");
    plotTitle->setGeometry(16, 12, 90, 32);
    plotInterval = makeLabel(ui->graph, { }, tr("최근 30초"), "caption", "muted");
    plotInterval->setGeometry(108, 12, 104, 32);
    plotTitle->raise();
    plotInterval->raise();
}

void MainWindow::buildControls()
{
    ui->controls->setFixedSize(320, 244);
    auto* layout = new QVBoxLayout(ui->controls);
    layout->setContentsMargins(16, 10, 16, 12);
    layout->setSpacing(0);
    auto* title = makeLabel(ui->controls, { }, tr("조작"), "heading");
    title->setFixedHeight(32);
    layout->addWidget(title);

    auto* settings = new QHBoxLayout;
    settings->setSpacing(5);
    estop = makeLabel(ui->controls, QStringLiteral("estop"));
    estop->setFixedHeight(32);
    settings->addWidget(estop, 1);
    rpmSetting = new QWidget(ui->controls);
    auto* rpmLayout = new QHBoxLayout(rpmSetting);
    rpmLayout->setContentsMargins(0, 0, 0, 0);
    rpmInput = new QSpinBox(rpmSetting);
    rpmInput->setObjectName(QStringLiteral("rpmInput"));
    rpmInput->setAccessibleName(tr("예제 목표 RPM"));
    rpmInput->setRange(1, TcpObserver::maxTargetRpm);
    rpmInput->setSuffix(QStringLiteral(" RPM"));
    rpmInput->setFixedSize(138, 32);
    rpmLayout->addWidget(rpmInput);
    settings->addWidget(rpmSetting);
    layout->addLayout(settings);

    const std::array<const char*, 3> names { "primary", "stop", "reset" };
    for (int index = 0; index < int(buttons.size()); ++index) {
        auto* button = new QPushButton(ui->controls);
        button->setObjectName(QString::fromLatin1(names[index]));
        button->setFixedHeight(44);
        connect(button, &QPushButton::clicked, this, [this, index] { handleControlClick(index); });
        buttons[index] = button;
    }
    layout->addSpacing(10);
    layout->addWidget(buttons[primaryButton]);
    layout->addSpacing(8);
    auto* secondary = new QHBoxLayout;
    secondary->setSpacing(8);
    secondary->addWidget(buttons[stopButton], 1);
    secondary->addWidget(buttons[resetButton], 1);
    layout->addLayout(secondary);
    layout->addSpacing(9);
    auto* commandRow = new QHBoxLayout;
    commandRow->setSpacing(8);
    command = makeLabel(ui->controls, QStringLiteral("command"), { }, { }, "muted");
    command->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    command->setFixedHeight(43);
    command->setProperty("previewText", true);
    command->installEventFilter(this);
    auto* commandText = new QVBoxLayout;
    commandText->setSpacing(0);
    commandText->addWidget(command);
    testFlow = makeLabel(ui->controls, QStringLiteral("testFlow"), { }, "caption");
    testFlow->setFixedHeight(20);
    testFlow->hide();
    commandText->addWidget(testFlow);
    commandRow->addLayout(commandText, 1);
    commandDetails = new QPushButton(tr("전문 보기"), ui->controls);
    commandDetails->setObjectName(QStringLiteral("commandDetails"));
    commandDetails->setFixedSize(78, 28);
    commandDetails->hide();
    connect(commandDetails, &QPushButton::clicked, this, &MainWindow::showCommandDetails);
    commandRow->addWidget(commandDetails);
    layout->addLayout(commandRow);

    setTabOrder(selector, rpmInput);
    setTabOrder(rpmInput, buttons[primaryButton]);
    setTabOrder(buttons[primaryButton], buttons[stopButton]);
    setTabOrder(buttons[stopButton], buttons[resetButton]);
    setTabOrder(buttons[resetButton], commandDetails);
}

void MainWindow::buildResult()
{
    ui->result->setFixedWidth(320);
    ui->result->setMinimumHeight(272);
    auto* layout = new QVBoxLayout(ui->result);
    layout->setContentsMargins(16, 12, 16, 16);
    layout->setSpacing(0);
    auto* title = makeLabel(ui->result, { }, tr("시험 결과"), "heading");
    title->setFixedHeight(34);
    layout->addWidget(title);
    layout->addSpacing(5);
    verdict = makeLabel(ui->result, QStringLiteral("verdict"), { }, "verdict");
    verdict->setFixedHeight(44);
    layout->addWidget(verdict);
    layout->addSpacing(7);
    scenario = makeLabel(ui->result, QStringLiteral("scenario"), { }, { }, "muted");
    scenario->setFixedHeight(30);
    layout->addWidget(scenario);
    layout->addSpacing(7);
    reason = new QTextEdit(ui->result);
    reason->setObjectName(QStringLiteral("reason"));
    reason->setAccessibleName(tr("시험 판정 사유"));
    reason->setReadOnly(true);
    reason->document()->setDocumentMargin(0);
    reason->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    reason->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    layout->addWidget(reason, 1);
    latency = makeLabel(ui->result, QStringLiteral("latency"), { }, { }, "muted");
    latency->setFixedHeight(36);
    layout->addWidget(latency);
    setTabOrder(commandDetails, reason);
}

void MainWindow::buildEvents()
{
    auto* layout = new QVBoxLayout(ui->events);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    moreEvents = new QPushButton(tr("이벤트 이력 열기"), ui->events);
    moreEvents->setObjectName(QStringLiteral("moreEvents"));
    moreEvents->setFixedHeight(44);
    connect(moreEvents, &QPushButton::clicked, this, &MainWindow::showEventHistory);
    layout->addWidget(moreEvents);

    eventsList = new QWidget(ui->events);
    eventsList->setObjectName(QStringLiteral("eventsList"));
    auto* contents = new QVBoxLayout(eventsList);
    contents->setContentsMargins(16, 4, 16, 0);
    contents->setSpacing(1);
    auto* heading = new QHBoxLayout;
    heading->addWidget(makeLabel(eventsList, { }, tr("최근 이벤트"), "heading"), 1);
    auto* full = new QPushButton(tr("전체 이력 보기"), eventsList);
    full->setObjectName(QStringLiteral("fullEvents"));
    full->setFixedSize(145, 44);
    connect(full, &QPushButton::clicked, this, &MainWindow::showEventHistory);
    heading->addWidget(full);
    contents->addLayout(heading);

    auto* rows = new QGridLayout;
    rows->setSpacing(0);
    rows->setColumnMinimumWidth(0, 99);
    rows->setColumnMinimumWidth(1, 120);
    rows->setColumnStretch(2, 1);
    for (size_t row = 0; row < eventLabels.size(); ++row) {
        for (size_t column = 0; column < eventLabels[row].size(); ++column) {
            auto* cell = makeLabel(eventsList, QStringLiteral("event%1_%2").arg(row).arg(column), { },
                column == 0 ? "caption" : "", column < 2 ? "muted" : "");
            cell->setFixedHeight(28);
            cell->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            cell->setProperty("previewText", true);
            cell->installEventFilter(this);
            rows->addWidget(cell, int(row), int(column));
            eventLabels[row][column] = cell;
        }
    }
    contents->addLayout(rows);
    contents->addStretch();
    layout->addWidget(eventsList);
    refreshEvents();
}

void MainWindow::selectSample(int index)
{
    if (tcpObserver || index < 0 || index >= samples.size())
        return;
    sample = samples.at(index).toObject();
    pendingOfflineButton = -1;
    rpmInput->setValue(300);
    setPreviewText(command, sample.value("command").toString());
    renderSample();
    reason->verticalScrollBar()->setValue(0);
    updateFocusRing();
}

void MainWindow::observeTcp(const QString& host, quint16 port, TcpObserver::Profile profile)
{
    if (tcpObserver)
        return;

    tcpObserver = new TcpObserver(host, port, this, profile);
    selector->hide();
    brandLabel->setFixedWidth(104);
    for (auto* badge : serviceLabels)
        badge->setFixedWidth(104);
    ui->dashboard->setMinimumWidth(liveDashboardMinWidth);
    auto* actualRpm = metricValues[0];
    actualRpm->ensurePolished();
    const int signedRpmWidth = actualRpm->fontMetrics().horizontalAdvance(QStringLiteral("-32767"));
    actualRpm->setFixedWidth(qMax(actualRpm->width(), signedRpmWidth + 4));
    command->setFixedHeight(22);
    testFlow->show();
    rpmInput->setAccessibleName(tr("운전 요청 RPM"));
    rpmInput->setToolTip(tr("운전 요청 RPM"));
    const auto validateRpmInput = [this] {
        const bool valid = rpmInput->hasAcceptableInput();
        if (rpmInputValid == valid)
            return;
        rpmInputValid = valid;
        rpmInput->setProperty("invalidInput", !valid);
        rpmInput->style()->unpolish(rpmInput);
        rpmInput->style()->polish(rpmInput);
        renderButtons();
    };
    connect(rpmInput->findChild<QLineEdit*>(), &QLineEdit::textEdited, this, validateRpmInput);
    connect(rpmInput, &QSpinBox::valueChanged, this, validateRpmInput);
    connect(tcpObserver, &TcpObserver::commandChanged, this, &MainWindow::renderButtons);
    connect(tcpObserver, &TcpObserver::backendSessionChanged, this, [this] {
        observation = ObservedState { };
        for (auto* dialog : findChildren<QDialog*>(Qt::FindDirectChildrenOnly))
            dialog->close();
    });
    connect(tcpObserver, &TcpObserver::statusChanged, this, [this] {
        const auto state = tcpObserver->state();
        if (state == TcpObserver::State::Fresh)
            return;
        if (state == TcpObserver::State::Stale)
            observation.expireSnapshot();
        else
            observation.clearStream();
        renderObservation();
    });
    connect(tcpObserver, &TcpObserver::packetReceived, this,
        [this](const QString& type, const QJsonObject& data, qint64 monoMs) {
            if (observation.receive(type, data, monoMs))
                renderObservation();
        });
    tcpObserver->start();
}

void MainWindow::renderObservation()
{
    sample = observation.dashboard();
    renderSample();
}

void MainWindow::renderSample()
{
    const QString mode = sample.value("mode").toString();
    const QString motorStatus = sample.value("motor").toString();

    updateBoardLayout();
    renderHeader(mode);
    if (boardDemoActive) {
        renderBoardDemo(mode, motorStatus);
        return;
    }
    renderMeasurements(mode, motorStatus);
    renderControls(mode);
    renderTestResult(motorStatus);
    renderRecentEvents();
}

void MainWindow::updateBoardLayout()
{
    const auto source = tcpObserver ? tcpObserver->source() : QString();
    const bool boardDemo = source.isEmpty() ? boardDemoActive : source == "fpga_demo";
    if (boardDemo == boardDemoActive)
        return;

    boardDemoActive = boardDemo;
    boardFooter->setVisible(boardDemo);
    for (auto* card : { ui->metrics, ui->controls, ui->result, ui->events })
        card->setVisible(!boardDemo);
    ui->dashboard->setMinimumSize(boardDemo ? QSize(660, 440) : QSize(liveDashboardMinWidth, 720));
    refreshEvents();
}

void MainWindow::renderBoardDemo(const QString& mode, const QString& motorStatus)
{
    const bool real = mode == "REAL";
    const bool test = mode == "TEST";
    const auto testStatus = sample.value("test").toString();
    const bool done = testStatus == "DEMO_DONE";
    const bool running = motorStatus == "RUNNING" || testStatus == "RUNNING";

    plotTitle->setText(tr("A/B 파형"));
    plotInterval->setText(real ? tr("실제 엔코더") : test ? tr("FPGA 시험 신호") : QString());
    auto waveform = demoWaveform();
    waveform.insert("board", true);
    waveform.insert("test", test);
    waveform.insert("real", real);
    waveform.insert("instant", !test);
    if (real || done)
        waveform.insert("progress", int(waveform.value("points").toArray().size()));
    rpmPlot->setDemoWaveform(waveform);

    boardStatusHeading->setText(real ? tr("REAL · 모터 구동") : test ? tr("TEST · NO_EDGE") : tr("USB 수신 상태"));
    boardStatus->setText(real ? (running ? tr("구동 신호 출력 중") : tr("구동 신호 정지"))
        : test ? (done ? tr("파형 재생 완료") : running ? tr("파형 재생 중") : tr("시험 대기"))
               : tr("FPGA 수신 대기"));
    setTone(boardStatus, done ? "good" : running ? "accent" : real || test ? "" : "attention");
    boardActionHeading->setText(test ? tr("시험 진행") : tr("Basys3 조작"));
    if (test) {
        boardStatusDetail->setText(done ? tr("2초 이후 A/B 전이 없음") : tr("FPGA 시험 신호 · 총 4초"));
        if (done) {
            boardAction->setText(tr("전이가 멈춘 파형 유지"));
            boardActionDetail->setText(tr("다시 재생하려면 BTNL"));
        } else if (running) {
            const bool injected = waveform.value("injected").toBool();
            boardAction->setText(injected ? tr("A/B 전이 중단") : tr("A/B 정상 전이 중"));
            boardActionDetail->setText(injected ? tr("마지막 신호 레벨 유지 · BTNR로 중단")
                                               : tr("처음 2초 · BTNR로 중단"));
        } else {
            boardAction->setText(tr("BTNL을 눌러 시험 시작"));
            boardActionDetail->setText(tr("BTNR로 중단"));
        }
        return;
    }
    boardStatusDetail->setText(real ? waveform.value("phase").toString() : tr("Basys3 USB 연결 확인"));
    boardAction->setText(real ? tr("BTNL을 누르는 동안 구동") : tr("REAL/TEST 스위치"));
    boardActionDetail->setText(real ? tr("최대 1초 · 버튼을 떼거나 BTNR로 정지")
                                   : tr("수신이 시작되면 선택한 모드가 표시됩니다"));
}

void MainWindow::renderHeader(const QString& mode)
{
    const QString sampleId = sample.value("id").toString();
    const auto tcpState = tcpObserver ? tcpObserver->state() : TcpObserver::State::Disconnected;
    const bool replay = tcpObserver ? tcpObserver->source() == "replay" : sampleId == "11_replay";
    const bool lost = sampleId == "10_lost";
    const bool reconnecting = sampleId == "12_reconnected";
    const bool stale = sample.value("motor") == "UNKNOWN" && !lost && !reconnecting;
    const auto services = sample.value("services").toObject();
    const auto serviceState = [this, &services](const char* key) {
        const QString status = services.value(QLatin1String(key)).toString();
        if (status == "OK")
            return tr("정상");
        if (status == "DISABLED")
            return tr("꺼짐");
        if (status == "DEGRADED")
            return tr("주의");
        if (tcpObserver && status == "OFFLINE")
            return tr("끊김");
        return tr("미확인");
    };
    const bool demo = !demoWaveform().isEmpty();
    const bool boardDemo = boardDemoActive;
    const std::array<QString, 4> serviceNames { demo || boardDemo ? QStringLiteral("TCP") : QStringLiteral("Jetson"),
        boardDemo ? tr("FPGA USB") : demo ? tr("모의 STM32") : QStringLiteral("STM32"),
        demo ? tr("모의 FPGA") : QStringLiteral("FPGA"), tr("기록") };
    std::array<QString, 4> serviceValues { lost ? tr("끊김") : tr("연결"),
        lost || reconnecting ? tr("미확인")
            : stale          ? tr("만료")
                             : tr("수신 중"),
        serviceState("fpga"), serviceState("log") };
    if (tcpObserver) {
        switch (tcpState) {
        case TcpObserver::State::Connecting:
            serviceValues[0] = tr("연결 중");
            break;
        case TcpObserver::State::Waiting:
            serviceValues[0] = tr("상태 대기");
            break;
        case TcpObserver::State::Fresh:
            serviceValues[0] = tr("연결");
            break;
        case TcpObserver::State::Stale:
            serviceValues[0] = tr("상태 만료");
            break;
        case TcpObserver::State::Disconnected:
            serviceValues[0] = tr("끊김");
            break;
        }
        const auto motorLink = sample.value("link");
        serviceValues[1] = motorLink == "fresh" ? (demo ? tr("수신") : tr("수신 중"))
            : motorLink == "stale"              ? tr("만료")
            : motorLink == "offline"            ? tr("끊김")
                                                : tr("미확인");
        serviceLabels[0]->setToolTip(tcpObserver->error());
        const auto reasons = sample.value("service_reasons").toObject();
        serviceLabels[2]->setToolTip(reasons.value("fpga").toString());
        serviceLabels[3]->setToolTip(reasons.value("log").toString());
    }
    replayCaption->setVisible(replay);
    for (size_t index = 0; index < serviceLabels.size(); ++index) {
        const auto& value = serviceValues[index];
        serviceLabels[index]->setVisible(!boardDemo || index < 2);
        serviceLabels[index]->setText(serviceNames[index] + " " + value);
        const bool warning = value == tr("끊김") || value == tr("만료") || value == tr("상태 만료") || value == tr("주의");
        const bool unavailable = value == tr("미확인") || value == tr("꺼짐") || value == tr("연결 중") || value == tr("상태 대기");
        setTone(serviceLabels[index], warning ? "attention" : unavailable ? "muted"
                                                                          : "good");
    }
    if (tcpObserver) {
        const QString streamSource = tcpObserver->source();
        const QString origin = boardDemo ? tr("FPGA 단독 시연")
            : demo                      ? tr("시뮬레이션")
            : replay                 ? tr("재생")
            : streamSource == "mock" ? tr("목업")
                                     : tr("관측");
        QString access = tr("읽기 전용");
        if (tcpObserver->controlEnabled()) {
            access = tcpObserver->profile() == TcpObserver::Profile::PowerOffTest ? tr("전원 차단 시험 전용")
                                                                                  : tr("모의 조작");
        }
        const QString modeLabel = boardDemo && mode != "REAL" && mode != "TEST" ? tr("모드 대기") : mode;
        sourceLabel->setText(tr("%1   ·   %2   ·   %3").arg(origin, modeLabel, access));
    } else {
        sourceLabel->setText(tr("모의 화면   ·   %1").arg(mode) + (replay ? tr("   ·   읽기 전용") : QString()));
    }
}

QJsonObject MainWindow::demoWaveform() const
{
    return tcpObserver && (tcpObserver->source() == "mock" || tcpObserver->source() == "fpga_demo")
        ? sample.value("demo_waveform").toObject()
        : QJsonObject();
}

void MainWindow::renderMeasurements(const QString& mode, const QString& motorStatus)
{
    QString fault = sample.value("fault_label").toString();
    if (tcpObserver) {
        const auto mask = sample.value("fault_mask");
        if (!mask.isDouble())
            fault = tr("고장 미확인");
        else if (mask.toInteger() != 0)
            fault = tr("고장 0x%1").arg(mask.toInteger(), 0, 16);
    }
    motorState->setText(motorStatus + (fault.isEmpty() ? QString() : QStringLiteral(" · ") + fault));
    const bool inactive = motorStatus == "STOPPED" || motorStatus == "UNKNOWN";
    setTone(motorState, motorStatus == "FAULT" ? "danger" : inactive ? "neutral"
                                                                     : "accent");
    const QString sampleMode = tcpObserver ? sample.value("rpm_source").toString() : mode;
    const QString source = sampleMode == "REAL" ? tr("실측 RPM")
        : sampleMode == "TEST"                  ? tr("시험 신호 RPM")
                                                : tr("RPM · 출처 미확인");
    rpmSource->setText(source);
    const std::array<const char*, 4> metricKeys { "current_rpm", "target_rpm", "current_ma", "bus_v" };
    const int voltagePrecision = tcpObserver ? 3 : 1;
    for (size_t index = 0; index < metricKeys.size(); ++index) {
        const QJsonValue value = sample.value(QLatin1String(metricKeys[index]));
        metricValues[index]->setText(numberText(value, index == 3 ? voltagePrecision : 0));
    }
    rpmPlot->setSeries(sample.value("graph_rpm_target_500ms").toArray(), source, tcpObserver != nullptr);
    const auto demoWave = demoWaveform();
    plotTitle->setText(demoWave.isEmpty() ? tr("회전 속도") : tr("A/B 파형"));
    plotInterval->setText(demoWave.isEmpty() ? tr("최근 30초") : tr("시뮬레이션"));
    rpmPlot->setDemoWaveform(demoWave);
}

void MainWindow::renderTestResult(const QString& motorStatus)
{
    const QString testStatus = sample.value("test").toString();
    const bool passed = testStatus == "PASS";
    const bool failed = testStatus == "FAIL";
    const bool inconclusive = testStatus == "INCONCLUSIVE";
    const bool finished = passed || failed || inconclusive || testStatus == "ABORTED";
    const bool running = testStatus == "ACTIVE" || testStatus == "RUNNING";

    const bool fpgaWaiting = tcpObserver && testStatus == "IDLE" && motorStatus == "TEST_ARMED";
    const bool fpgaActive = tcpObserver && testStatus == "IDLE" && motorStatus == "TEST_ACTIVE";
    if (tcpObserver) {
        static const QHash<QString, QString> titles {
            { "IDLE", tr("시험 대기") },
            { "RUNNING", tr("시험 진행 중") },
            { "PASS", tr("PASS  통과") },
            { "FAIL", tr("FAIL  실패") },
            { "INCONCLUSIVE", tr("판정 불가") },
            { "ABORTED", tr("시험 중단") },
            { "UNKNOWN", tr("상태 미확인") },
        };
        const QString waitingTitle = tcpObserver->source() == "mock" ? tr("시험 준비 확인") : tr("FPGA 시작 대기");
        const QString title = fpgaWaiting ? waitingTitle
            : fpgaActive                  ? tr("시험 진행 중")
                                          : titles.value(testStatus, testStatus);
        verdict->setText(title);
        verdict->setToolTip(sample.value("run_id").toString());
    } else {
        const QString prefix = passed || failed ? testStatus + QStringLiteral("  ") : QString();
        verdict->setText(prefix + sample.value("title").toString());
    }

    const bool inProgress = fpgaWaiting || fpgaActive || running || testStatus == "ARMED";
    setTone(verdict, passed ? "good" : failed ? "danger"
            : inconclusive                    ? "attention"
            : inProgress                      ? "accent"
                                              : "neutral");

    QString scenarioName = sample.value("scenario_id").toString();
    if (scenarioName.isEmpty())
        scenarioName = missingValue;
    const bool priorRun = tcpObserver && motorStatus == "TEST_ARMED" && finished;
    scenario->setText(priorRun ? tr("직전 시나리오   %1").arg(scenarioName)
                               : tr("시나리오   %1").arg(scenarioName));
    const QString reasonText = sample.value("reason").toString();
    if (reason->toPlainText() != reasonText)
        reason->setPlainText(reasonText);

    const auto response = sample.value("latency_ms");
    const auto limit = sample.value("limit_ms");
    const auto latencyNumber = [this](const QJsonValue& value) {
        QString formatted = numberText(value, tcpObserver ? 3 : 0);
        if (tcpObserver && formatted.contains('.')) {
            while (formatted.endsWith('0'))
                formatted.chop(1);
            if (formatted.endsWith('.'))
                formatted.chop(1);
        }
        return formatted;
    };
    QString latencyText = response.isDouble() ? tr("%1 ms").arg(latencyNumber(response)) : missingValue;
    if (response.isDouble() && limit.isDouble())
        latencyText += tr("   /   허용 %1 ms").arg(latencyNumber(limit));
    latency->setText(tr("FPGA 응답   %1").arg(latencyText));
    latency->setVisible((finished || running) && demoWaveform().isEmpty());
}

void MainWindow::renderRecentEvents()
{
    const auto events = sample.value(demoWaveform().isEmpty() ? "events" : "demo_events").toArray();
    for (size_t row = 0; row < eventLabels.size(); ++row) {
        const auto values = qsizetype(row) < events.size() ? events.at(qsizetype(row)).toArray() : QJsonArray();
        for (size_t column = 0; column < eventLabels[row].size(); ++column) {
            auto* cell = eventLabels[row][column];
            const QString value = values.at(qsizetype(column)).toString();
            setPreviewText(cell, value);
            cell->setVisible(!values.isEmpty());
        }
    }
}

void MainWindow::renderControls(const QString& mode)
{
    const auto emergency = sample.value("estop_active");
    const bool estopKnown = emergency.isBool();
    const bool estopActive = emergency.toBool();
    const QString estopStatus = !estopKnown ? tr("미확인") : estopActive ? tr("작동")
                                                                         : tr("해제");
    estop->setText(tr("비상정지  %1").arg(estopStatus));
    setTone(estop, !estopKnown ? "attention" : estopActive ? "danger"
                                                           : "muted");

    const bool supportsRpmInput = !tcpObserver || (tcpObserver->controlEnabled() && tcpObserver->profile() == TcpObserver::Profile::VirtualCan);
    rpmSetting->setVisible(mode == "REAL" && supportsRpmInput);
    renderButtons();
}

void MainWindow::renderButtons()
{
    const bool real = sample.value("mode") == "REAL";
    if (tcpObserver) {
        using Command = TcpObserver::Command;
        buttons[primaryButton]->setText(real ? tr("운전 시작") : tr("시험 준비"));
        buttons[stopButton]->setText(tr("정지"));
        buttons[resetButton]->setText(tr("고장 해제"));
        const bool primaryAllowed = tcpObserver->canRequest(real ? Command::StartReal : Command::ArmTest);
        buttons[primaryButton]->setEnabled(primaryAllowed && (!real || rpmInputValid));
        buttons[stopButton]->setEnabled(tcpObserver->canRequest(Command::Stop));
        buttons[resetButton]->setEnabled(tcpObserver->canRequest(Command::Reset));
        rpmInput->setEnabled(real && primaryAllowed);

        QString description = tcpObserver->commandStatus();
        if (description.isEmpty()) {
            if (tcpObserver->state() == TcpObserver::State::Waiting || tcpObserver->state() == TcpObserver::State::Connecting) {
                description = tr("첫 상태 수신 대기");
            } else if (!tcpObserver->controlEnabled()) {
                description = tr("읽기 전용");
            } else {
                description = tr("조작 요청 대기");
            }
        }
        QString flow;
        QString flowDetails;
        bool fpgaWarning = false;
        if (tcpObserver->controlEnabled()) {
            const auto motor = sample.value("motor");
            const bool live = tcpObserver->source() == "live";
            const auto fpgaStatus = sample.value("services").toObject().value("fpga");
            const bool liveTest = live && sample.value("mode") == "TEST" && motor != "UNKNOWN";
            fpgaWarning = liveTest && (fpgaStatus == "OFFLINE" || fpgaStatus == "DEGRADED");
            if (fpgaWarning) {
                flow = fpgaStatus == "OFFLINE" ? tr("FPGA UART 연결 확인") : tr("FPGA UART 상태 확인");
            } else if (motor == "TEST_ARMED") {
                flow = live ? tr("새 READY 상승 필요") : tr("목업 시험 준비 완료");
                if (live)
                    flowDetails = tr("배치 시작 요청 뒤 새 READY 상승이 필요합니다. READY가 먼저 올라갔다면 "
                                     "정지 후 다시 시험 준비하세요.");
            } else if (motor == "TEST_ACTIVE") {
                flow = tr("시험 진행 중");
            } else if (live && motor == "STOPPED" && !real && primaryAllowed) {
                flow = tr("새 배치는 Basys3 BTNL부터");
                flowDetails = tr("새 배치는 Basys3 BTNL을 누른 뒤 시험 준비를 요청합니다. 진행 중인 "
                                 "배치에서는 다음 회차를 위해 시험 준비만 다시 요청합니다.");
            }
        }
        if (real && !rpmInputValid)
            flow = tr("요청 RPM %1–%2 입력").arg(rpmInput->minimum()).arg(rpmInput->maximum());
        testFlow->setText(flow);
        testFlow->setToolTip(flowDetails);
        setTone(testFlow, real && !rpmInputValid ? "danger" : fpgaWarning ? "attention"
                                                                          : "accent");
        if (description != command->toolTip()) {
            command->setFixedHeight(description.contains('\n') ? 40 : 22);
            setPreviewText(command, description);
        }
        updateFocusRing();
        return;
    }
    const auto choices = sample.value("buttons").toArray();
    const auto emergency = sample.value("estop_active");
    const bool cleared = emergency.isBool() && !emergency.toBool();
    const QString id = sample.value("id").toString();
    const bool readOnly = id == "11_replay" || id == "10_lost" || id == "12_reconnected";
    for (int index = 0; index < int(buttons.size()); ++index) {
        const auto choice = choices.at(index).toArray();
        const bool requiresClearance = index == resetButton || (index == primaryButton && real);
        const bool emergencyPermits = index == stopButton || (!emergency.toBool() && (!requiresClearance || cleared));
        const bool pendingPermits = pendingOfflineButton == -1 || (index == stopButton && pendingOfflineButton != stopButton);
        buttons[index]->setText(choice.at(0).toString());
        buttons[index]->setEnabled(!readOnly && choice.at(1).toBool() && emergencyPermits && pendingPermits);
    }
    rpmInput->setEnabled(real && buttons[primaryButton]->isEnabled());
}

void MainWindow::handleControlClick(int buttonIndex)
{
    if (!buttons[buttonIndex]->isEnabled())
        return;
    if (tcpObserver) {
        using Command = TcpObserver::Command;
        const bool real = sample.value("mode") == "REAL";
        if (buttonIndex == primaryButton) {
            if (real && (!rpmInputValid || !rpmInput->hasAcceptableInput()))
                return;
            tcpObserver->request(real ? Command::StartReal : Command::ArmTest, real ? rpmInput->value() : 0);
        } else {
            tcpObserver->request(buttonIndex == stopButton ? Command::Stop : Command::Reset);
        }
        return;
    }

    QString text = buttons[buttonIndex]->text();
    if (buttonIndex == primaryButton && sample.value("mode") == "REAL")
        text += tr(" %1 RPM").arg(rpmInput->value());
    setPreviewText(command, tr("%1 요청 · 응답 대기").arg(text));
    pendingOfflineButton = buttonIndex;
    renderButtons();
    updateFocusRing();
}

void MainWindow::showCommandDetails()
{
    auto* dialog = new QDialog(this);
    dialog->setObjectName(QStringLiteral("commandDetailsDialog"));
    dialog->setWindowTitle(tr("명령 결과 전문"));
    dialog->resize(420, 230);
    auto* layout = new QVBoxLayout(dialog);
    auto* details = new QTextEdit(dialog);
    details->setObjectName(QStringLiteral("commandFullText"));
    details->setReadOnly(true);
    details->setPlainText(command->toolTip());
    layout->addWidget(details);
    auto* close = new QPushButton(tr("닫기"), dialog);
    connect(close, &QPushButton::clicked, dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    presentDetailsDialog(dialog);
}

void MainWindow::showEventHistory()
{
    auto* dialog = new QDialog(this);
    dialog->setObjectName(QStringLiteral("eventHistoryDialog"));
    dialog->setWindowTitle(tr("전체 이벤트 이력"));
    dialog->resize(560, 320);
    auto* layout = new QVBoxLayout(dialog);
    const auto events = sample.value("events").toArray();
    if (events.isEmpty()) {
        layout->addWidget(makeLabel(dialog, { }, tr("이벤트 없음")), 1);
    } else {
        auto* history = new QTableWidget(int(events.size()), 3, dialog);
        history->setObjectName(QStringLiteral("eventHistory"));
        history->setItemDelegate(new QItemDelegate(history));
        history->setAccessibleName(tr("전체 이벤트 이력"));
        history->setEditTriggers(QAbstractItemView::NoEditTriggers);
        history->setSelectionBehavior(QAbstractItemView::SelectRows);
        history->setWordWrap(true);
        history->setHorizontalHeaderLabels({ tr("시각"), tr("분류"), tr("내용") });
        history->verticalHeader()->hide();
        auto* header = history->horizontalHeader();
        header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        header->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        header->setSectionResizeMode(2, QHeaderView::Stretch);
        for (qsizetype row = 0; row < events.size(); ++row) {
            const auto values = events.at(row).toArray();
            for (int column = 0; column < 3 && column < values.size(); ++column) {
                const QString text = values.at(column).toString();
                auto* item = new QTableWidgetItem(text);
                item->setTextAlignment(Qt::AlignLeft | Qt::AlignTop);
                item->setToolTip(text);
                history->setItem(int(row), column, item);
            }
        }
        layout->addWidget(history, 1);
        connect(header, &QHeaderView::sectionResized, history, &QTableWidget::resizeRowsToContents,
            Qt::QueuedConnection);
        history->resizeRowsToContents();
    }
    auto* close = new QPushButton(tr("닫기"), dialog);
    connect(close, &QPushButton::clicked, dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    presentDetailsDialog(dialog);
}

void MainWindow::presentDetailsDialog(QDialog* dialog)
{
    if (!tcpObserver) {
        dialog->exec();
        delete dialog;
        return;
    }

    for (auto* existing : findChildren<QDialog*>(dialog->objectName(), Qt::FindDirectChildrenOnly)) {
        if (existing != dialog && existing->isVisible())
            existing->close();
    }
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->move(ui->scrollArea->viewport()->mapToGlobal(QPoint(32, 100)));
    dialog->show();
}

bool MainWindow::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Resize) {
        if (object == ui->scrollArea->viewport())
            refreshEvents();
        if (object == ui->dashboard)
            updateFocusRing();
    }
    if (event->type() == QEvent::Resize || event->type() == QEvent::FontChange || event->type() == QEvent::ToolTipChange) {
        auto* preview = qobject_cast<QLabel*>(object);
        if (preview && preview->property("previewText").toBool()) {
            if (preview == command && commandDetails) {
                const int fullWidth = ui->controls->width() - 32;
                commandDetails->setVisible(command->fontMetrics().horizontalAdvance(command->toolTip()) > fullWidth);
            }
            refreshPreviewText(preview);
        }
    }
    return QMainWindow::eventFilter(object, event);
}

void MainWindow::refreshEvents()
{
    if (boardDemoActive)
        return;
    const bool compact = ui->scrollArea->viewport()->height() < expandedEventsAt;
    ui->events->setFixedHeight(compact ? 44 : 204);
    moreEvents->setVisible(compact);
    eventsList->setVisible(!compact);
}

void MainWindow::updateFocusRing()
{
    QWidget* target = QApplication::focusWidget();
    if (target && rpmInput->isAncestorOf(target))
        target = rpmInput;
    const bool supported = target == rpmInput || target == selector || target == reason || target == moreEvents || target == commandDetails || (target && target->objectName() == "fullEvents") || std::find(buttons.begin(), buttons.end(), target) != buttons.end();
    if (!supported || !ui->dashboard->isAncestorOf(target) || !target->isEnabled() || !target->isVisibleTo(ui->dashboard)) {
        focusRing->hide();
        return;
    }

    const QPoint topLeft = target->mapTo(ui->dashboard, QPoint(0, 0));
    focusRing->setGeometry(QRect(topLeft, target->size()).adjusted(-3, -3, 3, 3));
    focusRing->raise();
    focusRing->show();
}
