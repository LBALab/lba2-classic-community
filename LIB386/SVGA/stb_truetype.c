/* stb_truetype's code (v1.26, https://github.com/nothings/stb), which SOURCES/OPTIONS/OPTIONS_FONT.CPP
 * calls. The only font it reads is the one built in. Changed here: four sizes are multiplied as
 * size_t, which CodeQL asks for. */
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
