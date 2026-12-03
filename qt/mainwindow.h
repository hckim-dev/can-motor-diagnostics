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

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void observeTcp(const QString &host, quint16 port,
                    TcpObserver::Profile profile = TcpObserver::Profile::Observe);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void buildHeader();
    void buildMetrics();
    void buildControls();
    void buildResult();
    void buildEvents();
    void selectSample(int index);
    void renderSample();
    void renderObservation();
    void renderButtons();
    void showLocalRequest(int buttonIndex);
    void showCommandDetails();
    void refreshEvents();
    void showEventHistory();
    void presentDetailsDialog(QDialog *dialog);
    void updateFocusRing();

    Ui::MainWindow *ui;
    QJsonArray samples;
    QJsonObject sample;
    TcpObserver *tcpObserver = nullptr;
    ObservedState observation;
    int pendingButton = -1;
    QComboBox *selector = nullptr;
    QLabel *brandLabel = nullptr;
    QLabel *replayCaption = nullptr;
    QLabel *sourceLabel = nullptr;
    std::array<QLabel *, 4> serviceLabels{};
    QLabel *motorState = nullptr;
    QLabel *rpmSource = nullptr;
    std::array<QLabel *, 4> metricValues{};
    RpmPlot *rpmPlot = nullptr;
    QLabel *estop = nullptr;
    QWidget *rpmSetting = nullptr;
    QSpinBox *rpm = nullptr;
    bool rpmInputValid = true;
    std::array<QPushButton *, 3> buttons{};
    QLabel *command = nullptr;
    QLabel *testFlow = nullptr;
    QPushButton *commandDetails = nullptr;
    QLabel *verdict = nullptr;
    QLabel *scenario = nullptr;
    QTextEdit *reason = nullptr;
    QLabel *latency = nullptr;
    QWidget *eventsList = nullptr;
    QPushButton *moreEvents = nullptr;
    std::array<std::array<QLabel *, 3>, 5> eventLabels{};
    QWidget *focusRing = nullptr;
};

#endif // MAINWINDOW_H
