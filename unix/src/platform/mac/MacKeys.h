#pragma once
#include <QChar>
#include <QKeySequence>

// Finds the macOS virtual keycode that produces `c` (unmodified) on the current keyboard
// layout, so shortcuts work on AZERTY/QWERTZ/Dvorak. Returns -1 if not found.
int macKeycodeForChar(QChar c);

// Maps a Qt key to a macOS virtual keycode (special keys from a table, characters via
// the layout). Returns -1 if unknown.
int macKeycodeForQtKey(int qtKey);
