#ifndef SPELL_H
#define SPELL_H

#include <X11/Xlib.h>
#include <X11/keysym.h>

/* Actions available for keybinds. */
enum {
	ACT_NONE,
	ACT_UP,       /* Move selection up one row */
	ACT_DOWN,     /* Move selection down one row */
	ACT_SELECT,   /* Launch selected item, or run typed command if no match */
	ACT_BACK,     /* Delete one character before cursor (UTF-8 aware) */
	ACT_DELWORD,  /* Delete previous word */
	ACT_CLEAR,    /* Clear the whole input line */
	ACT_COMPLETE, /* Replace input with the currently selected item name */
	ACT_EXIT      /* Close the launcher without launching */
};

typedef struct { unsigned mod; KeySym key; int act; } Key;
typedef struct { const char *name, *dir, *cmd; } App;

/* Font used for prompt, input, and result rows (Xft font name). */
static const char *FONT = "monospace:size=11";

/* Text shown before the input field. */
static const char *PROMPT = "> ";

/*
 * Cursor:
 *   CURSOR_CHAR = text cursor drawn after the input.
 *                 Examples: "|", "_", "" (empty string disables text cursor)
 *   CURSOR_W    = block cursor width in pixels.
 *                 Used only when CURSOR_CHAR is "".
 *                 Set to 0 to hide the block cursor too.
 */
static const char *CURSOR_CHAR = "|";
static const int   CURSOR_W    = 2;

/* Fallback terminal for desktop entries that request Terminal=true when $TERMINAL is unset. */
static const char *TERM_CMD = "xterm";

/*
 * Window position:
 *   WIN_X / WIN_Y = -1  -> center on screen
 *   WIN_X / WIN_Y = -2  -> stick to left / top edge
 *   WIN_X / WIN_Y = -3  -> stick to right / bottom edge
 *   WIN_X / WIN_Y >= 0  -> exact pixel coordinate
 */
static const int WIN_X = -1;
static const int WIN_Y = -1;

/* Window width in pixels. */
static const int WIN_W = 500;

/* Number of visible result rows below the input line. */
static const int LINES = 6;

/* Inner padding in pixels. PAD_X is horizontal text inset, PAD_Y is vertical row inset. */
static const int PAD_X = 12;
static const int PAD_Y = 8;

/* Window border thickness in pixels. Set to 0 to disable the border. */
static const int BORDER = 1;

/*
 * Colors (#RRGGBB).
 * BG     = window background
 * FG     = normal result text
 * INPUT  = typed input text
 * PROMPT = prompt text
 * SEL    = selected row background
 * SFG    = selected row text
 * BD     = window border
 * CUR    = cursor
 */
static const char *COL_BG     = "#1c1c1c";
static const char *COL_FG     = "#bcbcbc";
static const char *COL_INPUT  = "#eeeeee";
static const char *COL_PROMPT = "#9e9e9e";
static const char *COL_SEL    = "#5f87af";
static const char *COL_SFG    = "#eeeeee";
static const char *COL_BD     = "#3a3a3a";
static const char *COL_CUR    = "#eeeeee";

/*
 * Keybinds.
 *   mod = modifier mask: 0, ShiftMask, ControlMask, Mod1Mask, Mod4Mask (or a combination)
 *   key = X11 keysym (XK_*)
 *   act = action from the enum above
 */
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

/*
 * Custom apps.
 * Format: { "Name", "working/dir", "command" }
 *   name = label shown in the launcher
 *   dir  = working directory (supports "~"; use "" for default)
 *   cmd  = shell command to run
 *
 * Keep {0} as the final entry.
 * Desktop entries (.desktop files) are also loaded automatically.
 */
static const App apps[] = {
	{0},
	/* {"My App", "~/projects", "./run.sh"}, */
};

#endif
