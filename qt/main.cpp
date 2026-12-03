#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(MainWindow::tr("CAN DO 진단 대시보드"));
    parser.addHelpOption();
    const QCommandLineOption hostOption("host", MainWindow::tr("TCP 관측·조작 주소"), "host");
    const QCommandLineOption portOption("port", MainWindow::tr("TCP 관측 포트"), "port", "5000");
    parser.addOption(hostOption);
    parser.addOption(portOption);
    const QCommandLineOption profileOption(
        "profile", MainWindow::tr("연결 프로필 (observe, arm-mock, virtual-can, power-off-test)"), "profile",
        "observe");
    parser.addOption(profileOption);
    parser.process(app);

    const QString host = parser.value(hostOption).trimmed();
    using Profile = TcpObserver::Profile;
    const QHash<QString, Profile> profiles { { "observe", Profile::Observe },
        { "arm-mock", Profile::ArmMock },
        { "virtual-can", Profile::VirtualCan },
        { "power-off-test", Profile::PowerOffTest } };
    const QString profile = parser.value(profileOption);
    bool validPort = false;
    const ushort port = parser.value(portOption).toUShort(&validPort);
    if (!validPort || port == 0 || !profiles.contains(profile) || (host.isEmpty() && (parser.isSet(hostOption) || parser.isSet(portOption) || parser.isSet(profileOption))))
        parser.showHelp(1);

    MainWindow window;
    if (!host.isEmpty())
        window.observeTcp(host, port, profiles.value(profile));
    window.show();
    return app.exec();
}
