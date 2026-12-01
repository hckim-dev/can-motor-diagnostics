#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(MainWindow::tr("CAN DO 진단 대시보드"));
    parser.addHelpOption();
    const QCommandLineOption hostOption("host", MainWindow::tr("읽기 전용 TCP 관측 주소"), "host");
    const QCommandLineOption portOption("port", MainWindow::tr("TCP 관측 포트"), "port", "5000");
    parser.addOption(hostOption);
    parser.addOption(portOption);
    parser.process(app);

    const QString host = parser.value(hostOption).trimmed();
    bool validPort = false;
    const ushort port = parser.value(portOption).toUShort(&validPort);
    if (!validPort || port == 0 || (host.isEmpty() && (parser.isSet(hostOption) || parser.isSet(portOption))))
        parser.showHelp(1);

    MainWindow window;
    if (!host.isEmpty())
        window.observeTcp(host, port);
    window.show();
    return app.exec();
}
