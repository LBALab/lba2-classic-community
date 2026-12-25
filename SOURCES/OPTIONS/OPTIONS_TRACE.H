// One line per input and state change: "trace t=<ms> f=<frame> <what>".
#pragma once

void Menu_TraceOpen(const char *path); // NULL: stderr only
void Menu_TraceSetFrame(unsigned frame);
void Menu_TraceQuiet(bool on); // nothing on stderr (the file, if any, still gets every line)
// Both builds are GCC or clang (MinGW and llvm-mingw on Windows, Emscripten on the web).
void Menu_Trace(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
