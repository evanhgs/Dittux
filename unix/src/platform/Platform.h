#pragma once
#include "core/ClipFormats.h"

#include <QKeySequence>
#include <QList>
#include <QObject>
#include <functional>
#include <memory>

class QWidget;

// Watches the system clipboard and emits every non-empty, non-private change.
class ClipboardWatcher : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardWatcher(QObject *parent = nullptr);
    ~ClipboardWatcher() override;

    void start();
    void setPaused(bool paused);

signals:
    void changed(QList<ClipFormat> formats);

private:
    void startQClipboard();

    struct Impl;
    std::unique_ptr<Impl> d;
};

// Global hotkey. Not available on Wayland (setHotkey returns false there).
class HotkeyManager : public QObject
{
    Q_OBJECT
public:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    bool setHotkey(const QKeySequence &sequence);

signals:
    void activated();

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

// Removes the desktop shortcut registered by setHotkey (GNOME); no-op elsewhere.
void removeGlobalHotkey();

void writeClipboard(const QList<ClipFormat> &formats);
void rememberFrontApp();       // remember the app that should receive the paste
void pasteToPreviousApp();     // re-activate it and send Cmd+V (macOS)
void activateSelf();
void prepareFloatingWindow(QWidget *widget);
bool accessibilityTrusted(bool prompt);

// Calls onClick (on the Qt main thread) whenever the user clicks in another
// application's window. Needed on macOS, where clicking elsewhere does not
// reliably deactivate a floating tool window. No-op on Linux.
void startOutsideClickMonitor(std::function<void()> onClick);
void stopOutsideClickMonitor();
