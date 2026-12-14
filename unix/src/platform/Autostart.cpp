#include "Autostart.h"

#include "core/Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

const QString kAppId = QStringLiteral("fr.dittux.app");

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(content);
    return f.commit();
}

QString home() { return QDir::homePath(); }

#if defined(Q_OS_MACOS)

QString agentPath() { return home() + QStringLiteral("/Library/LaunchAgents/") + kAppId + QStringLiteral(".plist"); }

QString xmlEscape(QString s)
{
    return s.replace(QLatin1Char('&'), QStringLiteral("&amp;"))
        .replace(QLatin1Char('<'), QStringLiteral("&lt;"))
        .replace(QLatin1Char('>'), QStringLiteral("&gt;"));
}

#else

QString configHome()
{
    const QString env = qEnvironmentVariable("XDG_CONFIG_HOME");
    return env.isEmpty() ? home() + QStringLiteral("/.config") : env;
}

QString dataHome()
{
    const QString env = qEnvironmentVariable("XDG_DATA_HOME");
    return env.isEmpty() ? home() + QStringLiteral("/.local/share") : env;
}

QString autostartPath() { return configHome() + QStringLiteral("/autostart/") + kAppId + QStringLiteral(".desktop"); }
QString menuEntryPath() { return dataHome() + QStringLiteral("/applications/") + kAppId + QStringLiteral(".desktop"); }
QString iconPath() { return dataHome() + QStringLiteral("/icons/hicolor/256x256/apps/") + kAppId + QStringLiteral(".png"); }
QString installedAppImagePath() { return home() + QStringLiteral("/.local/bin/Dittux.AppImage"); }

// Desktop Entry Exec= quoting: double quotes around arguments with spaces.
QString execQuote(const QString &path)
{
    if (!path.contains(QLatin1Char(' ')) && !path.contains(QLatin1Char('"')))
        return path;
    QString e = path;
    e.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + e + QLatin1Char('"');
}

#endif

} // namespace

namespace Autostart {

QString launcherPath()
{
#if defined(Q_OS_MACOS)
    // .../Dittux.app/Contents/MacOS/Dittux -> .../Dittux.app
    return QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/../..")).canonicalPath();
#else
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    return appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage;
#endif
}

bool isEnabled()
{
#if defined(Q_OS_MACOS)
    return QFile::exists(agentPath());
#else
    return QFile::exists(autostartPath());
#endif
}

bool setEnabled(bool enabled)
{
#if defined(Q_OS_MACOS)
    if (!enabled)
        return !QFile::exists(agentPath()) || QFile::remove(agentPath());
    // "open" goes through Launch Services, like a double-click on the app.
    const QString plist = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n<dict>\n"
        "    <key>Label</key>\n    <string>%1</string>\n"
        "    <key>ProgramArguments</key>\n    <array>\n"
        "        <string>/usr/bin/open</string>\n        <string>%2</string>\n"
        "        <string>--args</string>\n        <string>--background</string>\n"
        "    </array>\n"
        "    <key>RunAtLoad</key>\n    <true/>\n"
        "</dict>\n</plist>\n")
                              .arg(kAppId, xmlEscape(launcherPath()));
    return writeFile(agentPath(), plist.toUtf8());
#else
    if (!enabled)
        return !QFile::exists(autostartPath()) || QFile::remove(autostartPath());
    const QString entry = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Dittux\n"
        "Exec=%1 --background\n"
        "Icon=%2\n"
        "Terminal=false\n"
        "NoDisplay=true\n"
        "X-GNOME-Autostart-enabled=true\n")
                              .arg(execQuote(launcherPath()), kAppId);
    return writeFile(autostartPath(), entry.toUtf8());
#endif
}

static bool runsFromInstalledLocation()
{
    const QString path = launcherPath();
#if defined(Q_OS_MACOS)
    // Not from the mounted .dmg, nor translocated by Gatekeeper.
    return path.endsWith(QStringLiteral("/Applications/Dittux.app"));
#else
    if (!qEnvironmentVariableIsEmpty("APPIMAGE"))
        return path == installedAppImagePath();
    return path.startsWith(QStringLiteral("/usr/")) || path.startsWith(QStringLiteral("/opt/"))
        || path.startsWith(home() + QStringLiteral("/.local/bin/"));
#endif
}

void enableOnFirstRun()
{
    // Development builds (run from the build directory) never register themselves.
    if (Settings::autostartConfigured() || !runsFromInstalledLocation())
        return;
    if (!isEnabled())
        setEnabled(true);
    Settings::setAutostartConfigured(true);
}

#if defined(Q_OS_LINUX)
QString installAppImage()
{
    const QString source = qEnvironmentVariable("APPIMAGE");
    const QString target = installedAppImagePath();
    if (source.isEmpty() || QFileInfo(source).canonicalFilePath() == QFileInfo(target).canonicalFilePath())
        return {};

    // Replace atomically: the installed copy may be running (update).
    QFile in(source);
    if (!in.open(QIODevice::ReadOnly))
        return {};
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly))
        return {};
    while (!in.atEnd())
        out.write(in.read(1 << 20));
    if (!out.commit())
        return {};
    QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup
                                      | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);

    QDir().mkpath(QFileInfo(iconPath()).absolutePath());
    QImage(QStringLiteral(":/icons/dittux.png")).save(iconPath(), "PNG");
    const QString entry = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Dittux\n"
        "GenericName=Clipboard manager\n"
        "GenericName[fr]=Gestionnaire de presse-papiers\n"
        "Comment=Clipboard history\n"
        "Comment[fr]=Historique du presse-papiers\n"
        "Exec=%1 --show\n"
        "Icon=%2\n"
        "Terminal=false\n"
        "Categories=Utility;\n"
        "Keywords=clipboard;paste;history;ditto;presse-papiers;\n"
        "StartupNotify=false\n"
        "SingleMainWindow=true\n")
                              .arg(execQuote(target), kAppId);
    writeFile(menuEntryPath(), entry.toUtf8());

    // The login item, if any, must now point to the installed copy.
    if (isEnabled()) {
        qputenv("APPIMAGE", target.toUtf8());
        setEnabled(true);
    }
    return target;
}
#endif

void uninstall()
{
    setEnabled(false);
#if !defined(Q_OS_MACOS)
    // Only what Dittux created itself: a .deb or the install script own their files.
    if (QFile::exists(installedAppImagePath())) {
        QFile::remove(installedAppImagePath());
        QFile::remove(menuEntryPath());
        QFile::remove(iconPath());
    }
#endif
}

} // namespace Autostart
