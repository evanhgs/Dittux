#include "Settings.h"

#include <QDir>
#include <QKeySequence>
#include <QSettings>
#include <QStandardPaths>

namespace {
QSettings &store()
{
    static QSettings s(QStringLiteral("Dittux"), QStringLiteral("Dittux"));
    return s;
}
} // namespace

namespace Settings {

QString defaultHotkey()
{
#if defined(Q_OS_MACOS)
    // Qt maps "Ctrl" to the Command key on macOS, so this is Cmd+`.
    return QStringLiteral("Ctrl+`");
#else
    // Ctrl+ù (French AZERTY keyboard).
    return QKeySequence(Qt::CTRL | Qt::Key_Ugrave).toString(QKeySequence::PortableText);
#endif
}

QString hotkey() { return store().value(QStringLiteral("hotkey"), defaultHotkey()).toString(); }
void setHotkey(const QString &s) { store().setValue(QStringLiteral("hotkey"), s); }

int maxClips()
{
    const int v = store().value(QStringLiteral("maxClips"), 500).toInt();
    return v > 0 ? v : 500;
}
void setMaxClips(int n) { store().setValue(QStringLiteral("maxClips"), n); }

QSize windowSize() { return store().value(QStringLiteral("windowSize"), QSize(420, 480)).toSize(); }
void setWindowSize(const QSize &size) { store().setValue(QStringLiteral("windowSize"), size); }

bool paused() { return store().value(QStringLiteral("paused"), false).toBool(); }
void setPaused(bool p) { store().setValue(QStringLiteral("paused"), p); }

bool autostartConfigured() { return store().value(QStringLiteral("autostartConfigured"), false).toBool(); }
void setAutostartConfigured(bool done) { store().setValue(QStringLiteral("autostartConfigured"), done); }

QString dbPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/Ditto.db");
}

} // namespace Settings
