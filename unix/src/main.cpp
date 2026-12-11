#include "core/Database.h"
#include "core/Settings.h"
#include "platform/Platform.h"
#include "ui/HotkeyDialog.h"
#include "ui/QuickPasteWindow.h"
#include "ui/TrayIcon.h"

#include <QApplication>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMessageBox>

namespace {
QString instanceName()
{
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = qEnvironmentVariable("USERNAME");
    return QStringLiteral("dittux-") + user;
}
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    // No organization name: keeps AppDataLocation at .../Dittux (QSettings gets its own org explicitly).
    QApplication::setApplicationName(QStringLiteral("Dittux"));
    QApplication::setApplicationVersion(QStringLiteral(DITTUX_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/dittux.png")));

    const QStringList args = app.arguments().mid(1);
    const bool showRequested = args.isEmpty() || args.contains(QStringLiteral("--show"));

    // Single instance: forward "show" to the running one.
    const QString serverName = instanceName();
    {
        QLocalSocket probe;
        probe.connectToServer(serverName);
        if (probe.waitForConnected(300)) {
            if (showRequested) {
                probe.write("show\n");
                probe.waitForBytesWritten(1000);
            }
            return 0;
        }
    }
    QLocalServer::removeServer(serverName); // stale socket from a crash
    QLocalServer server;
    if (!server.listen(serverName))
        qWarning("Dittux: cannot listen on local socket %s", qPrintable(serverName));

    Database db;
    if (!db.open(Settings::dbPath())) {
        QMessageBox::critical(nullptr, QObject::tr("Dittux"),
                              QObject::tr("Cannot open the database:\n%1\n%2").arg(Settings::dbPath(), db.lastError()));
        return 1;
    }

    QuickPasteWindow window(&db);

    ClipboardWatcher watcher;
    QObject::connect(&watcher, &ClipboardWatcher::changed, &app, [&](const QList<ClipFormat> &formats) {
        if (db.insertClip(formats, Settings::maxClips()) < 0)
            qWarning("Dittux: insert failed: %s", qPrintable(db.lastError()));
        else
            window.reload();
    });
    watcher.setPaused(Settings::paused());
    watcher.start();

    HotkeyManager hotkey;
    QObject::connect(&hotkey, &HotkeyManager::activated, &window, &QuickPasteWindow::showAtCursor);
    const QKeySequence sequence(Settings::hotkey(), QKeySequence::PortableText);
    hotkey.setHotkey(sequence);

    TrayIcon tray;
    tray.setHotkeyText(sequence.toString(QKeySequence::NativeText));
    tray.setPaused(Settings::paused());
    QObject::connect(&tray, &TrayIcon::showRequested, &window, &QuickPasteWindow::showAtCursor);
    QObject::connect(&tray, &TrayIcon::pauseToggled, &app, [&](bool paused) {
        Settings::setPaused(paused);
        watcher.setPaused(paused);
    });
    QObject::connect(&tray, &TrayIcon::changeHotkeyRequested, &app, [&] {
        HotkeyDialog dialog(&hotkey);
        QObject::connect(&dialog, &HotkeyDialog::hotkeyChanged, &tray, [&](const QKeySequence &seq) {
            tray.setHotkeyText(seq.toString(QKeySequence::NativeText));
        });
        activateSelf();
        dialog.exec();
    });
    QObject::connect(&tray, &TrayIcon::quitRequested, &app, &QApplication::quit);

    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (QLocalSocket *client = server.nextPendingConnection()) {
            QObject::connect(client, &QLocalSocket::readyRead, client, [&window, client] {
                if (client->readAll().contains("show"))
                    window.showAtCursor();
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            if (client->bytesAvailable() && client->readAll().contains("show"))
                window.showAtCursor();
        }
    });

    if (args.contains(QStringLiteral("--show")))
        window.showAtCursor();

    return app.exec();
}
