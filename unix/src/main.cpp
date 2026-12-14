#include "core/Database.h"
#include "core/Settings.h"
#include "platform/Autostart.h"
#include "platform/Platform.h"
#include "ui/HotkeyDialog.h"
#include "ui/QuickPasteWindow.h"
#include "ui/TrayIcon.h"

#include <QApplication>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMessageBox>
#include <QProcess>
#include <QThread>

namespace {
QString instanceName()
{
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = qEnvironmentVariable("USERNAME");
    return QStringLiteral("dittux-") + user;
}

// Sends one command line to the running instance; false if none is running.
bool sendToRunning(const QString &serverName, const QByteArray &line)
{
    QLocalSocket probe;
    probe.connectToServer(serverName);
    if (!probe.waitForConnected(300))
        return false;
    probe.write(line + "\n");
    probe.waitForBytesWritten(1000);
    return true;
}

// Asks the running instance to quit and waits until it is gone.
void quitRunning(const QString &serverName)
{
    if (!sendToRunning(serverName, "quit"))
        return;
    for (int i = 0; i < 40; ++i) {
        QThread::msleep(100);
        QLocalSocket probe;
        probe.connectToServer(serverName);
        if (!probe.waitForConnected(100))
            return;
    }
}
} // namespace

int main(int argc, char *argv[])
{
    // Before QApplication: works without a display or platform plugin.
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--version") == 0) {
            printf("Dittux %s\n", DITTUX_VERSION);
            return 0;
        }
    }
#if defined(Q_OS_LINUX)
    // GNOME (mutter) offers no Wayland protocol to watch the clipboard from the
    // background, but keeps the XWayland selection in sync and XFixes reports
    // every change to X clients: run through XWayland there (like CopyQ).
    // QT_QPA_PLATFORM=wayland still forces native Wayland.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("DISPLAY")
        && qEnvironmentVariable("XDG_SESSION_TYPE") == QStringLiteral("wayland")
        && qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QStringLiteral("GNOME"), Qt::CaseInsensitive))
        qputenv("QT_QPA_PLATFORM", "xcb");
#endif
    QApplication app(argc, argv);
    // No organization name: keeps AppDataLocation at .../Dittux (QSettings gets its own org explicitly).
    QApplication::setApplicationName(QStringLiteral("Dittux"));
    QApplication::setApplicationVersion(QStringLiteral(DITTUX_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/dittux.png")));
#if defined(Q_OS_LINUX)
    // Wayland app_id: lets the desktop match fr.dittux.app.desktop (name, icon).
    QGuiApplication::setDesktopFileName(QStringLiteral("fr.dittux.app"));
#endif

    const QStringList args = app.arguments().mid(1);
    const bool showRequested = args.isEmpty() || args.contains(QStringLiteral("--show"));
    const QString serverName = instanceName();

    // "dittux --uninstall": undo everything Dittux set up by itself. History is kept.
    if (args.contains(QStringLiteral("--uninstall"))) {
        quitRunning(serverName);
        removeGlobalHotkey();
        Autostart::uninstall();
        QMessageBox::information(nullptr, QObject::tr("Dittux"),
                                 QObject::tr("Dittux has been uninstalled. Your clip history is kept in:\n%1")
                                     .arg(Settings::dbPath()));
        return 0;
    }

#if defined(Q_OS_LINUX)
    // Started from a downloaded AppImage: install it (or update the installed
    // copy), then run the installed copy instead.
    if (const QString installed = Autostart::installAppImage(); !installed.isEmpty()) {
        quitRunning(serverName);
        QProcess::startDetached(installed, {QStringLiteral("--show")});
        return 0;
    }
#endif

    // Single instance: forward "show" to the running one.
    {
        // Forward the Wayland activation token (set by the desktop when it runs
        // our shortcut command) so the running instance may take the focus.
        QByteArray token = qgetenv("XDG_ACTIVATION_TOKEN");
        if (token.isEmpty())
            token = qgetenv("DESKTOP_STARTUP_ID");
        if (sendToRunning(serverName, showRequested ? "show " + token : QByteArray("ping")))
            return 0;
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

    Autostart::enableOnFirstRun();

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
    tray.setLaunchAtLogin(Autostart::isEnabled());
    QObject::connect(&tray, &TrayIcon::launchAtLoginToggled, &app, [&](bool enabled) {
        if (!Autostart::setEnabled(enabled))
            qWarning("Dittux: cannot change the launch at login setting");
        Settings::setAutostartConfigured(true);
        tray.setLaunchAtLogin(Autostart::isEnabled());
    });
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
    QObject::connect(&tray, &TrayIcon::clearHistoryRequested, &window, &QuickPasteWindow::clearHistory);
    QObject::connect(&tray, &TrayIcon::quitRequested, &app, &QApplication::quit);

    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (QLocalSocket *client = server.nextPendingConnection()) {
            auto handle = [&window, client] {
                while (client->canReadLine()) {
                    const QByteArray line = client->readLine().trimmed();
                    if (line == "quit") {
                        QCoreApplication::quit();
                        return;
                    }
                    if (!line.startsWith("show"))
                        continue;
                    const QByteArray token = line.mid(4).trimmed();
                    if (!token.isEmpty())
                        qputenv("XDG_ACTIVATION_TOKEN", token); // consumed by Qt's Wayland plugin
                    window.showAtCursor();
                }
            };
            QObject::connect(client, &QLocalSocket::readyRead, client, handle);
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            handle();
        }
    });

    if (args.contains(QStringLiteral("--show")))
        window.showAtCursor();

    return app.exec();
}
