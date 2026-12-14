#pragma once
// Terminal's own settings (velocity-terminal --settings: Terminal ▸ Settings…, ⌘,), kept in
// ~/.config/velocityos/apps/terminal.conf (sphere/prefs.h):
//   fontSize 11..20, spacing compact|normal|relaxed, cursor block|underline|bar, cursorBlink,
//   appearance system|light|dark, glass, bellDot, shell ("" = the login shell, else a path),
//   newTabDir same|home, scrollback (lines), onExit close|keep, useOther (kitty / Console when installed)
#include "sphere/prefs.h"

sphere::AppPrefs& terminalPrefs();
int runTerminalSettings(int argc, char** argv);
