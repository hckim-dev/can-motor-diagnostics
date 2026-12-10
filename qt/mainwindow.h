#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "observedstate.h"
#include "tcpobserver.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMainWindow>
#include <array>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QComboBox;
class QDialog;
class QLabel;
class QPushButton;
class QSpinBox;
class QTextEdit;
class RpmPlot;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    void observeTcp(const QString& host, quint16 port,
        TcpObserver::Profile profile = TcpObserver::Profile::Observe);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void buildHeader();
    void buildMetrics();
    void buildControls();
    void buildResult();
    void buildEvents();
    void buildBoardFooter();

    void selectSample(int index);
    void renderObservation();
    void renderSample();
    void renderHeader(const QString& mode);
    void updateBoardLayout();
    void renderBoardDemo(const QString& mode, const QString& motorStatus);
    QJsonObject demoWaveform() const;
    void renderMeasurements(const QString& mode, const QString& motorStatus);
    void renderControls(const QString& mode);
    void renderTestResult(const QString& motorStatus);
    void renderRecentEvents();
    void renderButtons();

    void handleControlClick(int buttonIndex);
    void showCommandDetails();
    void showEventHistory();
    void presentDetailsDialog(QDialog* dialog);
    void refreshEvents();
    void updateFocusRing();

    Ui::MainWindow* ui;
    QJsonArray samples;
    QJsonObject sample;
    TcpObserver* tcpObserver = nullptr;
    ObservedState observation;
    int pendingOfflineButton = -1;

    QComboBox* selector = nullptr;
    QLabel* brandLabel = nullptr;
    QLabel* replayCaption = nullptr;
    QLabel* sourceLabel = nullptr;
    std::array<QLabel*, 4> serviceLabels { };

    QLabel* motorState = nullptr;
    QLabel* rpmSource = nullptr;
    std::array<QLabel*, 4> metricValues { };
    RpmPlot* rpmPlot = nullptr;
    QLabel* plotTitle = nullptr;
    QLabel* plotInterval = nullptr;

    QLabel* estop = nullptr;
    QWidget* rpmSetting = nullptr;
    QSpinBox* rpmInput = nullptr;
    bool rpmInputValid = true;
    std::array<QPushButton*, 3> buttons { };
    QLabel* command = nullptr;
    QLabel* testFlow = nullptr;
    QPushButton* commandDetails = nullptr;

    QLabel* verdict = nullptr;
    QLabel* scenario = nullptr;
    QTextEdit* reason = nullptr;
    QLabel* latency = nullptr;

    QWidget* eventsList = nullptr;
    QPushButton* moreEvents = nullptr;
    std::array<std::array<QLabel*, 3>, 5> eventLabels { };
    QWidget* focusRing = nullptr;

    bool boardDemoActive = false;
    QWidget* boardFooter = nullptr;
    QLabel* boardStatusHeading = nullptr;
    QLabel* boardStatus = nullptr;
    QLabel* boardStatusDetail = nullptr;
    QLabel* boardActionHeading = nullptr;
    QLabel* boardAction = nullptr;
    QLabel* boardActionDetail = nullptr;
};

#endif // MAINWINDOW_H
