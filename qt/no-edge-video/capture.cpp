#include "mainwindow.h"
#include "tcpobserver.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QTest>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (argc < 2 || argc > 3)
        return 1;
    quint16 port = 15001;
    if (argc == 3) {
        bool valid = false;
        port = app.arguments().at(2).toUShort(&valid);
        if (!valid || !port)
            return 1;
    }
    QDir output(app.arguments().at(1));
    if (!output.mkpath("."))
        return 1;
    MainWindow window;
    window.observeTcp("127.0.0.1", port, TcpObserver::Profile::VirtualCan);
    window.resize(1440, 900);
    window.show();
    auto* prepare = window.findChild<QPushButton*>("primary");
    const auto* state = window.findChild<QLabel*>("motorState");
    const auto* verdict = window.findChild<QLabel*>("verdict");
    QElapsedTimer wait;
    wait.start();
    while (!prepare->isEnabled() && wait.elapsed() < 12000)
        QTest::qWait(50);
    if (!prepare->isEnabled())
        return 2;

    const auto grab = [&window] {
        QImage image = window.grab().toImage();
        if (image.size() != window.size())
            image = image.scaled(window.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        image.setDevicePixelRatio(1);
        return image;
    };

    QElapsedTimer capture;
    capture.start();
    bool sawArmed = false, sawActive = false, sawFault = false;
    constexpr int fps = 12;
    for (int frame = 0; frame < 10 * fps; ++frame) {
        const int delay = frame * 1000 / fps - capture.elapsed();
        if (delay > 0)
            QTest::qWait(delay);
        if (frame == fps)
            QTest::mouseClick(prepare, Qt::LeftButton);
        sawArmed |= state->text().contains("TEST_ARMED");
        sawActive |= state->text().contains("TEST_ACTIVE");
        sawFault |= state->text().contains("FAULT");
        auto image = grab();
        if (frame >= fps - 3 && frame < fps + 5) {
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(QColor("#FFCD83"), 4));
            const auto center = prepare->mapTo(&window, prepare->rect().center());
            painter.drawEllipse(center, 18, 18);
        }
        if (!image.save(output.filePath(QString("frame-%1.png").arg(frame, 3, 10, QChar('0')))))
            return 3;
    }
    if (!sawArmed || !sawActive || !sawFault || !verdict->text().contains("PASS"))
        return 4;
    return grab().save(output.filePath("qt-no-edge-result.png")) ? 0 : 3;
}
