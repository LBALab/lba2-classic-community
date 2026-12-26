// Keys and buttons (OPTIONS_KEYS.CPP): the page itself comes to the menu through
// MenuBindings_Pages (OPTIONS_PARTS.H). Here is what else the menu asks of it.
#pragma once

// A key or button bound to `action` ("Save", "Load", "Options") was pressed this frame.
bool MenuBindings_ActionPressed(const char *action);
// A legend key ("Enter", "Esc", "Del", "Tab", "Space") as the pad names it after a pad press.
const char *MenuBindings_LegendKey(const char *key);
int MenuBindings_LegendPadFamily(); // whose buttons the legend names (OPTIONS_PADICONS.H); 0: keys
