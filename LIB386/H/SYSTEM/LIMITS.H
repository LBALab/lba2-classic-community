#pragma once

/// Max length of a path, its terminator included. Must not be below what the system
/// itself opens on Windows (MAX_PATH, 260) and macOS (PATH_MAX, 1024), or a path that
/// is good there gets cut or refused here. Linux opens 4095 characters.
/// A buffer that receives a path is sized by this and never by a number of its own, and
/// a table of paths does not go on the stack.
#define ADELINE_MAX_PATH 1024

/// Max char length for disk component of path (Eg: C:\, A:\, etc...)
#define ADELINE_MAX_DRIVE 3

/// Max char length for directory component of path
#define ADELINE_MAX_DIR 256

/// Max char length for filename component of path
#define ADELINE_MAX_FILENAME 256

/// Maximum screen resolution of Y axis. Sizes the static TabOffLine[] /
/// TabOffPhysLine[] line-offset tables and bounds the runtime resolution
/// switch (see RES_MAX_H in RES_CATALOG.H, kept in sync). 1080 enables 1080p.
#define ADELINE_MAX_Y_RES 1080
