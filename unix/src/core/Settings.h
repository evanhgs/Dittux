#pragma once
#include <QSize>
#include <QString>

// Thin wrapper over QSettings("Dittux", "Dittux").
namespace Settings {

QString defaultHotkey();
QString hotkey();               // QKeySequence::PortableText
void setHotkey(const QString &portableText);

int maxClips();                 // default 500
void setMaxClips(int n);

QSize windowSize();
void setWindowSize(const QSize &size);

bool paused();
void setPaused(bool paused);

bool autostartConfigured();     // launch at login was set up on the first run
void setAutostartConfigured(bool done);

QString dbPath();               // <AppDataLocation>/Ditto.db (directory is created)

} // namespace Settings
