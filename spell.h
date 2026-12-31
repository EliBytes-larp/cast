#ifndef SPELL_H
#define SPELL_H

#include <X11/Xlib.h>
#include <X11/keysym.h>

enum { ACT_NONE, ACT_UP, ACT_DOWN, ACT_SELECT, ACT_BACK, ACT_DELWORD, ACT_CLEAR, ACT_COMPLETE, ACT_EXIT };
typedef struct { unsigned mod; KeySym key; int act; } Key;
typedef struct { const char *name, *dir, *cmd; } App;

static const char *FONT        = "monospace:size=11";
static const char *PROMPT      = "> ";
static const char *CURSOR_CHAR = "|";
static const int   CURSOR_W    = 2;
static const char *TERM_CMD    = "xterm";

/* -1 center, -2 left/top, -3 right/bottom, >=0 exact */
static const int WIN_X  = -1;
static const int WIN_Y  = -1;
static const int WIN_W  = 500;
static const int LINES  = 6;
static const int PAD_X  = 12;
static const int PAD_Y  = 8;
static const int BORDER = 1;

static const char *COL_BG     = "#222222";
static const char *COL_FG     = "#bbbbbb";
static const char *COL_INPUT  = "#eeeeee";
static const char *COL_PROMPT = "#bbbbbb";
static const char *COL_SEL    = "#005577";
static const char *COL_SFG    = "#eeeeee";
static const char *COL_BD     = "#444444";
static const char *COL_CUR    = "#eeeeee";

static const Key keys[] = {
	{0,           XK_Up,        ACT_UP},
	{0,           XK_Down,      ACT_DOWN},
	{ControlMask, XK_p,         ACT_UP},
	{ControlMask, XK_n,         ACT_DOWN},
	{0,           XK_Return,    ACT_SELECT},
	{0,           XK_KP_Enter,  ACT_SELECT},
	{ShiftMask,   XK_Tab,       ACT_UP},
	{0,           XK_ISO_Left_Tab, ACT_UP},
	{0,           XK_Tab,       ACT_COMPLETE},
	{0,           XK_BackSpace, ACT_BACK},
	{ControlMask, XK_h,         ACT_BACK},
	{ControlMask, XK_w,         ACT_DELWORD},
	{ControlMask, XK_u,         ACT_CLEAR},
	{0,           XK_Escape,    ACT_EXIT},
	{ControlMask, XK_c,         ACT_EXIT},
};

static const App apps[] = {
	{0},
	/* {"Name", "~/dir", "command"}, */
};

#endif
