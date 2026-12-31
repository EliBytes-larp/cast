#define _XOPEN_SOURCE 700
#include "spell.h"
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>

#define MAX_APPS 768
#define MAX_NAME 128
#define MAX_CMD  512
#define MAX_DIR  256
#define MAX_IN   256

typedef struct { char name[MAX_NAME], cmd[MAX_CMD], dir[MAX_DIR]; int score; } Item;

static Item pool[MAX_APPS], *view[MAX_APPS];
static int pool_n, view_n, sel, scroll, in_len, run = 1, ret = 1;
static char inbuf[MAX_IN];
static Display *dpy;
static int scr, sw, sh, ww, wh, fh, asc;
static Window root, win;
static Drawable buf;
static GC gc;
static XftDraw *xd;
static XftFont *font;
static XftColor c_bg, c_fg, c_input, c_prompt, c_sel, c_sfg, c_bd, c_cur;

static int lo(int c) { return tolower((unsigned char)c); }

static void xftcol(XftColor *out, const char *name) {
	Visual *v = DefaultVisual(dpy, scr);
	Colormap cm = DefaultColormap(dpy, scr);
	if (!XftColorAllocName(dpy, v, cm, name, out)) {
		XRenderColor w = {0xffff, 0xffff, 0xffff, 0xffff};
		XftColorAllocValue(dpy, v, cm, &w, out);
	}
}

static int tw(const char *s, int n) {
	XGlyphInfo e;
	if (n < 0) n = strlen(s);
	XftTextExtentsUtf8(dpy, font, (const FcChar8 *)s, n, &e);
	return e.xOff;
}

static void fill(int x, int y, int w, int h, unsigned long c) {
	XSetForeground(dpy, gc, c);
	XFillRectangle(dpy, buf, gc, x, y, w, h);
}

static void drawtxt(int x, int y, const char *s, int n, XftColor *c) {
	if (n < 0) n = strlen(s);
	XftDrawStringUtf8(xd, c, font, x, y + asc, (const FcChar8 *)s, n);
}

static void expand_tilde(const char *in, char *out, size_t n) {
	if (in[0] == '~') {
		const char *home = getenv("HOME"); if (!home) home = "";
		if (in[1] == '\0') snprintf(out, n, "%s", home);
		else if (in[1] == '/') snprintf(out, n, "%s%s", home, in + 1);
		else snprintf(out, n, "%s", in);
	} else snprintf(out, n, "%s", in);
}

static int score_name(const char *name, const char *q, int qlen) {
	if (!qlen) return 0;
	int nlen = strlen(name);
	if (qlen > nlen) return 10000 + nlen;
	for (int i = 0; i < qlen; i++) {
		if (lo(name[i]) != lo(q[i])) goto sub;
	}
	if (nlen == qlen) return -1000;
sub:
	for (int i = 0; i <= nlen - qlen; i++) {
		int j = 0;
		while (j < qlen && lo(name[i + j]) == lo(q[j])) j++;
		if (j == qlen) return i;
	}
	int qi = 0, gaps = 0, first = -1, last = -1;
	for (int i = 0; i < nlen && qi < qlen; i++) {
		if (lo(name[i]) == lo(q[qi])) {
			if (first < 0) first = i;
			if (last >= 0) gaps += i - last - 1;
			last = i; qi++;
		}
	}
	if (!qi) return 10000 + nlen;
	return (qlen - qi) * 100 + first + gaps * 2 + nlen / 4;
}

static int cmp_score(const void *a, const void *b) {
	const Item *ia = *(const Item *const *)a, *ib = *(const Item *const *)b;
	if (ia->score != ib->score) return ia->score - ib->score;
	int la = strlen(ia->name), lb = strlen(ib->name);
	if (la != lb) return la - lb;
	return strcmp(ia->name, ib->name);
}

static void add_app(const char *name, const char *cmd, const char *dir) {
	if (!name || !*name || !cmd || !*cmd || pool_n >= MAX_APPS) return;
	for (int i = 0; i < pool_n; i++) if (!strcmp(pool[i].name, name)) return;
	Item *it = &pool[pool_n++];
	snprintf(it->name, sizeof(it->name), "%s", name);
	snprintf(it->cmd, sizeof(it->cmd), "%s", cmd);
	snprintf(it->dir, sizeof(it->dir), "%s", dir ? dir : "");
	it->score = 0;
}

static void strip_codes(const char *in, char *out, size_t n) {
	size_t o = 0;
	for (size_t i = 0; in[i] && o + 1 < n; i++) {
		if (in[i] == '%' && in[i + 1]) { i++; continue; }
		out[o++] = in[i];
	}
	while (o > 0 && isspace((unsigned char)out[o - 1])) o--;
	out[o] = '\0';
}

static void parse_desktop(const char *path) {
	FILE *f = fopen(path, "r");
	if (!f) return;
	char line[1024], name[MAX_NAME] = "", exec[MAX_CMD] = "", type[64] = "";
	int nodisp = 0, hidden = 0, term = 0, insec = 0;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (line[0] == '[') { insec = !strcmp(line, "[Desktop Entry]"); continue; }
		if (!insec) continue;
		char *eq = strchr(line, '='); if (!eq) continue;
		*eq = '\0';
		char *k = line, *v = eq + 1;
		if (!strcmp(k, "Name") && !name[0]) snprintf(name, sizeof(name), "%s", v);
		else if (!strcmp(k, "Exec") && !exec[0]) snprintf(exec, sizeof(exec), "%s", v);
		else if (!strcmp(k, "Type")) snprintf(type, sizeof(type), "%s", v);
		else if (!strcmp(k, "NoDisplay")) nodisp = !strcmp(v, "true") || !strcmp(v, "1");
		else if (!strcmp(k, "Hidden")) hidden = !strcmp(v, "true") || !strcmp(v, "1");
		else if (!strcmp(k, "Terminal")) term = !strcmp(v, "true") || !strcmp(v, "1");
	}
	fclose(f);
	if (!name[0] || !exec[0] || hidden || nodisp) return;
	if (type[0] && strcmp(type, "Application")) return;
	char cmd[MAX_CMD]; strip_codes(exec, cmd, sizeof(cmd)); if (!cmd[0]) return;
	if (term) {
		const char *t = getenv("TERMINAL"); if (!t || !*t) t = TERM_CMD;
		char full[MAX_CMD]; snprintf(full, sizeof(full), "%.200s -e %.300s", t, cmd);
		add_app(name, full, "");
	} else add_app(name, cmd, "");
}

static void load_dir(const char *path) {
	DIR *d = opendir(path);
	if (!d) return;
	for (struct dirent *de; (de = readdir(d));) {
		const char *dot = strrchr(de->d_name, '.');
		if (!dot || strcmp(dot, ".desktop")) continue;
		char full[PATH_MAX];
		int n = snprintf(full, sizeof(full), "%s/%s", path, de->d_name);
		if (n > 0 && (size_t)n < sizeof(full)) parse_desktop(full);
	}
	closedir(d);
}

static void load_apps(void) {
	for (int i = 0; i < (int)(sizeof(apps) / sizeof(apps[0])); i++)
		if (apps[i].name && *apps[i].name) add_app(apps[i].name, apps[i].cmd, apps[i].dir);
	const char *home = getenv("HOME"), *xdg = getenv("XDG_DATA_HOME");
	char buf[PATH_MAX], tmp[PATH_MAX];
	if (xdg && *xdg) snprintf(buf, sizeof(buf), "%.4050s/applications", xdg);
	else if (home) snprintf(buf, sizeof(buf), "%.4030s/.local/share/applications", home);
	else buf[0] = 0;
	if (buf[0]) load_dir(buf);
	const char *dirs = getenv("XDG_DATA_DIRS");
	if (!dirs || !*dirs) dirs = "/usr/local/share:/usr/share";
	snprintf(tmp, sizeof(tmp), "%.4095s", dirs);
	for (char *p = tmp; *p;) {
		char *end = strchr(p, ':'); if (end) *end = '\0';
		snprintf(buf, sizeof(buf), "%.4080s/applications", p);
		load_dir(buf);
		if (!end) break;
		p = end + 1;
	}
}

static void refilter(void) {
	view_n = 0;
	if (!in_len) {
		for (int i = 0; i < pool_n; i++) { pool[i].score = 0; view[view_n++] = &pool[i]; }
	} else {
		for (int i = 0; i < pool_n; i++) {
			int s = score_name(pool[i].name, inbuf, in_len);
			if (s < 10000) { pool[i].score = s; view[view_n++] = &pool[i]; }
		}
	}
	if (view_n > 1) qsort(view, view_n, sizeof(Item *), cmp_score);
	if (sel >= view_n) sel = view_n ? view_n - 1 : 0;
	if (sel < 0) sel = 0;
	if (scroll > sel) scroll = sel;
	if (sel >= scroll + LINES) scroll = sel - LINES + 1;
}

static void launch(const char *cmd, const char *dir) {
	pid_t pid = fork();
	if (pid) return;
	setsid();
	if (dpy) close(ConnectionNumber(dpy));
	if (dir && dir[0]) { char d[PATH_MAX]; expand_tilde(dir, d, sizeof(d)); if (chdir(d)) {} }
	execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
	_exit(127);
}

static void draw(void) {
	int lh = fh + PAD_Y * 2;
	fill(0, 0, ww, wh, c_bg.pixel);
	int x = PAD_X;
	drawtxt(x, (lh - fh) / 2, PROMPT, -1, &c_prompt);
	x += tw(PROMPT, -1);
	drawtxt(x, (lh - fh) / 2, inbuf, in_len, &c_input);
	int cx = x + tw(inbuf, in_len);
	if (CURSOR_CHAR && *CURSOR_CHAR) drawtxt(cx, (lh - fh) / 2, CURSOR_CHAR, -1, &c_cur);
	else if (CURSOR_W > 0) fill(cx, PAD_Y + 1, CURSOR_W, fh - 2, c_cur.pixel);
	int shown = view_n - scroll; if (shown > LINES) shown = LINES;
	for (int i = 0; i < shown; i++) {
		int idx = scroll + i, y = lh + i * lh, on = idx == sel;
		if (on) fill(0, y, ww, lh, c_sel.pixel);
		drawtxt(PAD_X, y + (lh - fh) / 2, view[idx]->name, -1, on ? &c_sfg : &c_fg);
	}
	if (win) XCopyArea(dpy, buf, win, gc, 0, 0, ww, wh, 0, 0);
	XFlush(dpy);
}

static void act(int a) {
	if (a == ACT_UP) {
		if (sel > 0) { sel--; if (sel < scroll) scroll = sel; }
	} else if (a == ACT_DOWN) {
		if (sel + 1 < view_n) { sel++; if (sel >= scroll + LINES) scroll = sel - LINES + 1; }
	} else if (a == ACT_SELECT) {
		if (view_n > 0) launch(view[sel]->cmd, view[sel]->dir);
		else if (in_len > 0) launch(inbuf, "");
		ret = 0; run = 0;
	} else if (a == ACT_BACK) {
		if (in_len > 0) {
			while (in_len > 0 && (inbuf[in_len - 1] & 0xc0) == 0x80) in_len--;
			if (in_len > 0) in_len--;
			inbuf[in_len] = '\0';
			sel = scroll = 0; refilter();
		}
	} else if (a == ACT_DELWORD) {
		if (in_len > 0) {
			while (in_len > 0 && inbuf[in_len - 1] == ' ') in_len--;
			while (in_len > 0 && inbuf[in_len - 1] != ' ') {
				if ((inbuf[in_len - 1] & 0xc0) == 0x80) { while (in_len > 0 && (inbuf[in_len - 1] & 0xc0) == 0x80) in_len--; if (in_len > 0) in_len--; }
				else in_len--;
			}
			inbuf[in_len] = '\0';
			sel = scroll = 0; refilter();
		}
	} else if (a == ACT_CLEAR) {
		inbuf[0] = '\0'; in_len = sel = scroll = 0; refilter();
	} else if (a == ACT_COMPLETE) {
		if (view_n > 0) {
			snprintf(inbuf, sizeof(inbuf), "%s", view[sel]->name);
			in_len = strlen(inbuf);
			sel = scroll = 0; refilter();
		}
	} else if (a == ACT_EXIT) {
		ret = 1; run = 0;
	}
}

static void on_sig(int s) { (void)s; _exit(1); }

static int lock_instance(void) {
	char p[256];
	snprintf(p, sizeof(p), "/tmp/.cast-%u.lock", (unsigned)getuid());
	int fd = open(p, O_CREAT | O_RDWR, 0600);
	if (fd < 0) return 1;
	if (flock(fd, LOCK_EX | LOCK_NB) == 0) {
		char b[32]; int n = snprintf(b, sizeof(b), "%ld", (long)getpid());
		if (ftruncate(fd, 0) == 0 && write(fd, b, n) >= 0) {}
		fcntl(fd, F_SETFD, FD_CLOEXEC);
		return 1;
	}
	char b[32] = {0};
	if (read(fd, b, sizeof(b) - 1) > 0) {
		pid_t old = (pid_t)atol(b);
		if (old > 1 && old != getpid()) kill(old, SIGTERM);
	}
	close(fd);
	return 0;
}

static void setup(void) {
	dpy = XOpenDisplay(NULL);
	if (!dpy) { fprintf(stderr, "cast: cannot open display\n"); exit(1); }
	scr = DefaultScreen(dpy); root = RootWindow(dpy, scr);
	sw = DisplayWidth(dpy, scr); sh = DisplayHeight(dpy, scr);
	font = XftFontOpenName(dpy, scr, FONT);
	if (!font) { fprintf(stderr, "cast: cannot load font\n"); exit(1); }
	fh = font->ascent + font->descent; asc = font->ascent;
	int lh = fh + PAD_Y * 2;
	ww = WIN_W > 0 ? WIN_W : 500;
	wh = lh * (LINES + 1) + BORDER * 2;
	int wx = (WIN_X == -1) ? (sw - ww) / 2 : (WIN_X == -2) ? 0 : (WIN_X == -3) ? sw - ww - BORDER * 2 : WIN_X;
	int wy = (WIN_Y == -1) ? (sh - wh) / 2 : (WIN_Y == -2) ? 0 : (WIN_Y == -3) ? sh - wh - BORDER * 2 : WIN_Y;
	xftcol(&c_bg, COL_BG); xftcol(&c_fg, COL_FG); xftcol(&c_input, COL_INPUT); xftcol(&c_prompt, COL_PROMPT);
	xftcol(&c_sel, COL_SEL); xftcol(&c_sfg, COL_SFG); xftcol(&c_bd, COL_BD); xftcol(&c_cur, COL_CUR);
	buf = XCreatePixmap(dpy, root, ww, wh, DefaultDepth(dpy, scr));
	gc = XCreateGC(dpy, buf, 0, NULL);
	xd = XftDrawCreate(dpy, buf, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr));
	draw();
	XSetWindowAttributes wa;
	wa.override_redirect = True;
	wa.background_pixmap = buf;
	wa.border_pixel = c_bd.pixel;
	wa.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | VisibilityChangeMask;
	win = XCreateWindow(dpy, root, wx, wy, ww, wh, BORDER, DefaultDepth(dpy, scr), InputOutput,
		DefaultVisual(dpy, scr), CWOverrideRedirect | CWBackPixmap | CWBorderPixel | CWEventMask, &wa);
	Atom wtype = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
	Atom dialog = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False);
	Atom state = XInternAtom(dpy, "_NET_WM_STATE", False);
	Atom above = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
	Atom sticky = XInternAtom(dpy, "_NET_WM_STATE_STICKY", False);
	Atom desk = XInternAtom(dpy, "_NET_WM_DESKTOP", False);
	Atom states[2] = {above, sticky};
	long all = 0xFFFFFFFF;
	XChangeProperty(dpy, win, wtype, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dialog, 1);
	XChangeProperty(dpy, win, state, XA_ATOM, 32, PropModeReplace, (unsigned char *)states, 2);
	XChangeProperty(dpy, win, desk, XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&all, 1);
	XMapRaised(dpy, win);
	for (int i = 0; i < 100 && XGrabKeyboard(dpy, win, True, GrabModeAsync, GrabModeAsync, CurrentTime) != GrabSuccess; i++) {
		struct timespec ts = {0, 1000000}; nanosleep(&ts, NULL);
	}
	for (int i = 0; i < 50 && XGrabPointer(dpy, win, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime) != GrabSuccess; i++) {
		struct timespec ts = {0, 1000000}; nanosleep(&ts, NULL);
	}
	XSetInputFocus(dpy, win, RevertToPointerRoot, CurrentTime);
	XFlush(dpy);
}

int main(void) {
	if (!lock_instance()) return 0;
	signal(SIGTERM, on_sig);
	signal(SIGINT, on_sig);
	signal(SIGHUP, on_sig);
	setlocale(LC_CTYPE, "");
	XSetLocaleModifiers("");
	load_apps();
	refilter();
	setup();
	XEvent ev;
	while (run) {
		XNextEvent(dpy, &ev);
		if (ev.type == Expose) { if (ev.xexpose.count == 0) draw(); continue; }
		if (ev.type == VisibilityNotify) {
			XMapRaised(dpy, win);
			draw();
			continue;
		}
		if (ev.type == ButtonPress) {
			XButtonEvent *be = &ev.xbutton;
			if (be->x < 0 || be->y < 0 || be->x >= ww || be->y >= wh) { if (be->button != Button4 && be->button != Button5) { ret = 1; run = 0; } continue; }
			if (be->button == Button4) { act(ACT_UP); if (run) draw(); continue; }
			if (be->button == Button5) { act(ACT_DOWN); if (run) draw(); continue; }
			if (be->button == Button1) {
				int lh = fh + PAD_Y * 2;
				if (be->y >= lh) {
					int idx = scroll + (be->y - lh) / lh;
					if (idx >= 0 && idx < view_n) {
						if (idx == sel) act(ACT_SELECT);
						else { sel = idx; draw(); continue; }
					}
				}
				if (run) draw();
			}
			continue;
		}
		if (ev.type != KeyPress) continue;
		KeySym ks = NoSymbol; char b[32];
		int len = XLookupString(&ev.xkey, b, sizeof(b) - 1, &ks, NULL);
		if (len < 0) len = 0;
		b[len] = '\0';
		unsigned st = ev.xkey.state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
		int a = ACT_NONE;
		for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
			unsigned need = keys[i].mod & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
			unsigned got = (need & ShiftMask) ? st : (st & ~ShiftMask);
			if (keys[i].key == ks && need == got) { a = keys[i].act; break; }
		}
		int changed = 0;
		if (a == ACT_NONE && (st & (ControlMask | Mod1Mask | Mod4Mask)) == 0 && len > 0 && (unsigned char)b[0] >= 0x20 && b[0] != 0x7f) {
			if (in_len + len < MAX_IN - 1) {
				memcpy(inbuf + in_len, b, len); in_len += len; inbuf[in_len] = '\0';
				sel = scroll = 0; refilter(); changed = 1;
			}
		} else if (a != ACT_NONE) { act(a); changed = 1; }
		if (run && changed) draw();
	}
	XCloseDisplay(dpy);
	return ret;
}
