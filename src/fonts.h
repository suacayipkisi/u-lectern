/* The fonts the program asks for, best first. Each list is good for Pango and for CSS alike. On Windows the generic
 * names are no help: there monospace is Courier New, which has none of the signs Claude Code draws with, and Pango looks
 * for a missing character only in the families it was given. */
#pragma once

#ifdef _WIN32
#define FONT_TEXT_FIRST "Inter Variable Text" /* InterVariable.ttf's name in DirectWrite */
#define FONT_TEXT FONT_TEXT_FIRST ",Inter Variable,Segoe UI,Segoe UI Symbol,sans-serif"
#define FONT_CODE_FIRST "Cascadia Mono" /* comes with Windows 11 */
#define FONT_CODE FONT_CODE_FIRST ",Consolas,Segoe UI Symbol,Segoe UI Emoji,monospace"
#define FONT_MATH "Latin Modern Roman,Cambria,Cambria Math,Segoe UI Symbol,serif"
#else
#define FONT_TEXT_FIRST "Inter Variable"
#define FONT_TEXT FONT_TEXT_FIRST ",sans-serif"
#define FONT_CODE_FIRST "monospace"
#define FONT_CODE "monospace"
#define FONT_MATH "Latin Modern Roman,STIX Two Text,STIX Two Math,Noto Serif,Noto Sans Math,serif"
#endif
