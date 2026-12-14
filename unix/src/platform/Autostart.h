#pragma once
#include <QString>

// Integration with the desktop session: launch at login, and on Linux the
// self-installation of the AppImage. Plain files only, no platform API:
//   Linux  ~/.config/autostart/fr.dittux.app.desktop
//   macOS  ~/Library/LaunchAgents/fr.dittux.app.plist
namespace Autostart {

// What the login item / desktop shortcut must run: the AppImage file when
// running from one, the .app bundle on macOS, otherwise the executable.
QString launcherPath();

bool isEnabled();
bool setEnabled(bool enabled);

// First launch only: enable launch at login (the user can turn it off from
// the tray menu; that choice is kept).
void enableOnFirstRun();

#if defined(Q_OS_LINUX)
// Running from an AppImage that is not the installed copy: copies it to
// ~/.local/bin/Dittux.AppImage, adds the menu entry and icon, and returns the
// installed path (to relaunch from). Returns an empty string otherwise.
QString installAppImage();
#endif

// Removes the login item, the menu entry and the copied AppImage (Linux) and
// the global shortcut. The clip history is kept.
void uninstall();

} // namespace Autostart
