/*
 * xkeyboardtest - a tiny graphical X keyboard tester.
 *
 * Renders a PC keyboard whose key labels come from the *current* XKB
 * layout, and visualises four things at once:
 *   - which keys have ever been pressed this session,
 *   - which keys are held down right now,
 *   - the last key that went down,
 *   - the last key that came up.
 *
 * Text is drawn either with a core X11 font (the default, pure-Xorg
 * path) or, when built with -Dxft=enabled, with Xft so that the full
 * Unicode repertoire is available (e.g. the Euro sign).  Everything
 * else - the window, the key faces - is Xlib + Xrender regardless.
 */

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <X11/extensions/Xrender.h>

#ifdef HAVE_XFT
#include <X11/Xft/Xft.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Physical layout description.                                        */
/*                                                                     */
/* Positions are in "key units" (1.0 == one standard key).  Keys are  */
/* identified by their standard XKB 4-char name (TLDE, AE01, LALT...). */
/* Those names are layout-independent, so the same table works on a   */
/* French AZERTY or a German QWERTZ box; only the printed labels move. */
/* Keys carrying a non-empty fallback label always show it; the rest  */
/* (the alphanumeric block) take their label from the live keymap.    */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *xkb;       /* XKB key name, e.g. "AE01"            */
    const char *fallback;  /* forced label, or "" to use keymap    */
    float x, y, w, h;      /* position/size in key units           */
} KeyDef;

#define U 1.0f

static const KeyDef layout[] = {
    /* function row */
    {"ESC",  "Esc",  0.0f, 0.0f, U,    U},
    {"FK01", "F1",   2.0f, 0.0f, U,    U},
    {"FK02", "F2",   3.0f, 0.0f, U,    U},
    {"FK03", "F3",   4.0f, 0.0f, U,    U},
    {"FK04", "F4",   5.0f, 0.0f, U,    U},
    {"FK05", "F5",   6.5f, 0.0f, U,    U},
    {"FK06", "F6",   7.5f, 0.0f, U,    U},
    {"FK07", "F7",   8.5f, 0.0f, U,    U},
    {"FK08", "F8",   9.5f, 0.0f, U,    U},
    {"FK09", "F9",  11.0f, 0.0f, U,    U},
    {"FK10", "F10", 12.0f, 0.0f, U,    U},
    {"FK11", "F11", 13.0f, 0.0f, U,    U},
    {"FK12", "F12", 14.0f, 0.0f, U,    U},
    {"PRSC", "PrSc",15.5f, 0.0f, U,    U},
    {"SCLK", "ScLk",16.5f, 0.0f, U,    U},
    {"PAUS", "Paus",17.5f, 0.0f, U,    U},

    /* number row */
    {"TLDE", "",     0.0f, 1.25f, U,    U},
    {"AE01", "",     1.0f, 1.25f, U,    U},
    {"AE02", "",     2.0f, 1.25f, U,    U},
    {"AE03", "",     3.0f, 1.25f, U,    U},
    {"AE04", "",     4.0f, 1.25f, U,    U},
    {"AE05", "",     5.0f, 1.25f, U,    U},
    {"AE06", "",     6.0f, 1.25f, U,    U},
    {"AE07", "",     7.0f, 1.25f, U,    U},
    {"AE08", "",     8.0f, 1.25f, U,    U},
    {"AE09", "",     9.0f, 1.25f, U,    U},
    {"AE10", "",    10.0f, 1.25f, U,    U},
    {"AE11", "",    11.0f, 1.25f, U,    U},
    {"AE12", "",    12.0f, 1.25f, U,    U},
    {"BKSP", "Bksp",13.0f, 1.25f, 2.0f, U},
    {"INS",  "Ins", 15.5f, 1.25f, U,    U},
    {"HOME", "Home",16.5f, 1.25f, U,    U},
    {"PGUP", "PgUp",17.5f, 1.25f, U,    U},

    /* upper row */
    {"TAB",  "Tab",  0.0f, 2.25f, 1.5f, U},
    {"AD01", "",     1.5f, 2.25f, U,    U},
    {"AD02", "",     2.5f, 2.25f, U,    U},
    {"AD03", "",     3.5f, 2.25f, U,    U},
    {"AD04", "",     4.5f, 2.25f, U,    U},
    {"AD05", "",     5.5f, 2.25f, U,    U},
    {"AD06", "",     6.5f, 2.25f, U,    U},
    {"AD07", "",     7.5f, 2.25f, U,    U},
    {"AD08", "",     8.5f, 2.25f, U,    U},
    {"AD09", "",     9.5f, 2.25f, U,    U},
    {"AD10", "",    10.5f, 2.25f, U,    U},
    {"AD11", "",    11.5f, 2.25f, U,    U},
    {"AD12", "",    12.5f, 2.25f, U,    U},
    {"BKSL", "\\",  13.5f, 2.25f, 1.5f, U},
    {"DELE", "Del", 15.5f, 2.25f, U,    U},
    {"END",  "End", 16.5f, 2.25f, U,    U},
    {"PGDN", "PgDn",17.5f, 2.25f, U,    U},

    /* home row */
    {"CAPS", "Caps", 0.0f, 3.25f, 1.75f, U},
    {"AC01", "",     1.75f,3.25f, U,    U},
    {"AC02", "",     2.75f,3.25f, U,    U},
    {"AC03", "",     3.75f,3.25f, U,    U},
    {"AC04", "",     4.75f,3.25f, U,    U},
    {"AC05", "",     5.75f,3.25f, U,    U},
    {"AC06", "",     6.75f,3.25f, U,    U},
    {"AC07", "",     7.75f,3.25f, U,    U},
    {"AC08", "",     8.75f,3.25f, U,    U},
    {"AC09", "",     9.75f,3.25f, U,    U},
    {"AC10", "",    10.75f,3.25f, U,    U},
    {"AC11", "",    11.75f,3.25f, U,    U},
    {"RTRN", "Enter",12.75f,3.25f,2.25f, U},

    /* shift row */
    {"LFSH", "Shift",0.0f, 4.25f, 2.25f, U},
    {"AB01", "",     2.25f,4.25f, U,    U},
    {"AB02", "",     3.25f,4.25f, U,    U},
    {"AB03", "",     4.25f,4.25f, U,    U},
    {"AB04", "",     5.25f,4.25f, U,    U},
    {"AB05", "",     6.25f,4.25f, U,    U},
    {"AB06", "",     7.25f,4.25f, U,    U},
    {"AB07", "",     8.25f,4.25f, U,    U},
    {"AB08", "",     9.25f,4.25f, U,    U},
    {"AB09", "",    10.25f,4.25f, U,    U},
    {"AB10", "",    11.25f,4.25f, U,    U},
    {"RTSH", "Shift",12.25f,4.25f,2.75f, U},
    {"UP",   "Up",  16.5f, 4.25f, U,    U},

    /* bottom row */
    {"LCTL", "Ctrl", 0.0f, 5.25f, 1.25f, U},
    {"LWIN", "Win",  1.25f,5.25f, 1.25f, U},
    {"LALT", "Alt",  2.5f, 5.25f, 1.25f, U},
    {"SPCE", "",     3.75f,5.25f, 6.25f, U},
    {"RALT", "Alt", 10.0f, 5.25f, 1.25f, U},
    {"RWIN", "Win", 11.25f,5.25f, 1.25f, U},
    {"COMP", "Menu",12.5f, 5.25f, 1.25f, U},
    {"RCTL", "Ctrl",13.75f,5.25f, 1.25f, U},
    {"LEFT", "Lt",  15.5f, 5.25f, U,    U},
    {"DOWN", "Dn",  16.5f, 5.25f, U,    U},
    {"RGHT", "Rt",  17.5f, 5.25f, U,    U},

    /* numeric keypad (labels are layout-independent, so forced) */
    {"NMLK", "Num", 19.0f, 1.25f, U,    U},
    {"KPDV", "/",   20.0f, 1.25f, U,    U},
    {"KPMU", "*",   21.0f, 1.25f, U,    U},
    {"KPSU", "-",   22.0f, 1.25f, U,    U},
    {"KP7",  "7",   19.0f, 2.25f, U,    U},
    {"KP8",  "8",   20.0f, 2.25f, U,    U},
    {"KP9",  "9",   21.0f, 2.25f, U,    U},
    {"KPAD", "+",   22.0f, 2.25f, U,    2.0f},
    {"KP4",  "4",   19.0f, 3.25f, U,    U},
    {"KP5",  "5",   20.0f, 3.25f, U,    U},
    {"KP6",  "6",   21.0f, 3.25f, U,    U},
    {"KP1",  "1",   19.0f, 4.25f, U,    U},
    {"KP2",  "2",   20.0f, 4.25f, U,    U},
    {"KP3",  "3",   21.0f, 4.25f, U,    U},
    {"KPEN", "Ent", 22.0f, 4.25f, U,    2.0f},
    {"KP0",  "0",   19.0f, 5.25f, 2.0f, U},
    {"KPDL", ".",   21.0f, 5.25f, U,    U},
};

#define NKEYS  ((int)(sizeof(layout) / sizeof(layout[0])))

/* Overall keyboard extent in key units, derived from the table so the
 * layout stays the single source of truth: add or move keys and the
 * window scales itself, no constants to keep in sync. */
static void kbd_extent(float *uw, float *uh)
{
    int i;
    *uw = *uh = 0.0f;
    for (i = 0; i < NKEYS; i++) {
        float r = layout[i].x + layout[i].w;
        float b = layout[i].y + layout[i].h;
        if (r > *uw) *uw = r;
        if (b > *uh) *uh = b;
    }
}

/* Per-physical-key runtime state.
 *
 * Labels mimic a real keycap: a main glyph, the shifted symbol printed
 * small in the top-left corner, and the AltGr (level-3) symbol small in
 * the bottom-right.  Letter keys collapse to a single uppercase glyph.
 * All three come from the live layout. */
typedef struct {
    KeyCode kc;        /* resolved keycode, or 0 if absent on this kbd */
    char    main[12];  /* primary label                                */
    char    shift[8];  /* shifted symbol (top-left), or ""             */
    char    alt[8];    /* AltGr symbol (bottom-right), or ""           */
    int     centered;  /* draw main centred (letters/named keys)?      */
    int     ever;      /* has been pressed at least once               */
    int     down;      /* currently held                               */
} KeyState;

/* ------------------------------------------------------------------ */

typedef struct {
    Display      *dpy;
    int           screen;
    Window        win;
    Visual       *visual;
    Colormap      cmap;
    int           depth;
    Atom          wm_delete;

    XFontStruct  *font;             /* main label font (core path)     */
    XFontStruct  *small;            /* corner-symbol font (core path)  */
    GC            text_gc;          /* core GC, used only for text     */
#ifdef HAVE_XFT
    XftDraw      *xft;              /* bound to the back buffer        */
    XftFont      *xfont;            /* main label font                 */
    XftFont      *xsmall;           /* corner-symbol font              */
    XftColor      xdark, xlight;    /* ink colours                     */
#endif

    Pixmap        buf;              /* back buffer                     */
    Picture       buf_pic;          /* Xrender picture over the buffer */
    int           buf_w, buf_h;
    XRenderPictFormat *fmt;

    KeyState      keys[NKEYS];
    int           last_down;        /* index into keys[], or -1        */
    int           last_up;          /* index into keys[], or -1        */
} App;

/* --- small helpers ------------------------------------------------- */

static XRenderColor rgb(unsigned r, unsigned g, unsigned b)
{
    XRenderColor c;
    c.red   = r * 257;   /* 0..255 -> 0..65535 */
    c.green = g * 257;
    c.blue  = b * 257;
    c.alpha = 0xffff;
    return c;
}

static void fill(App *a, XRenderColor c, int x, int y, int w, int h)
{
    XRenderFillRectangle(a->dpy, PictOpSrc, a->buf_pic, &c, x, y, w, h);
}

/* Resolve XKB key name -> keycode, using the live keyboard names. */
static KeyCode keycode_for_name(XkbDescPtr xkb, const char *name)
{
    int kc;
    if (!xkb || !xkb->names || !xkb->names->keys)
        return 0;
    for (kc = xkb->min_key_code; kc <= xkb->max_key_code; kc++) {
        char buf[5];
        int i;
        memcpy(buf, xkb->names->keys[kc].name, 4);
        buf[4] = '\0';
        for (i = 3; i >= 0 && (buf[i] == ' ' || buf[i] == '\0'); i--)
            buf[i] = '\0';
        if (strcmp(buf, name) == 0)
            return (KeyCode)kc;
    }
    return 0;
}

/* Lowercase a Latin-1 code point (used only to spot upper/lower letter
 * pairs so a key shows a single uppercase glyph). */
static int latin1_lower(int c)
{
    if (c >= 'A' && c <= 'Z')                return c + 0x20;
    if (c >= 0xc0 && c <= 0xde && c != 0xd7) return c + 0x20;  /* À-Þ */
    return c;
}

/* Unicode code point for a keysym, or -1 if there is no sensible glyph.
 * Covers ASCII, Latin-1, the direct keysym->Unicode range, the Euro
 * sign and the common dead keys (mapped to a spacing diacritic). */
static long keysym_to_ucs(KeySym ks)
{
    if (ks >= 0x20 && ks <= 0x7e) return (long)ks;            /* ASCII   */
    if (ks >= 0xa0 && ks <= 0xff) return (long)ks;            /* Latin-1 */
    if ((ks & 0xff000000) == 0x01000000)                     /* U+xxxx  */
        return (long)(ks & 0x00ffffff);
    switch (ks) {
    case XK_EuroSign:        return 0x20ac;  /* €  (not in Latin-1)     */
    case XK_dead_grave:      return '`';
    case XK_dead_acute:      return 0xb4;    /* ´ */
    case XK_dead_circumflex: return '^';
    case XK_dead_tilde:      return '~';
    case XK_dead_macron:     return 0xaf;    /* ¯ */
    case XK_dead_diaeresis:  return 0xa8;    /* ¨ */
    case XK_dead_abovering:  return 0xb0;    /* ° */
    case XK_dead_cedilla:    return 0xb8;    /* ¸ */
    }
    return -1;
}

/* The drawable glyph (code point) for a keysym, or 0 if none.  The core
 * font path is limited to Latin-1; the Xft path takes anything. */
static int glyph_for_keysym(KeySym ks)
{
    long cp = keysym_to_ucs(ks);
    if (cp < 0x20)
        return 0;
#ifndef HAVE_XFT
    if (cp > 0xff)
        return 0;
#endif
    return (int)cp;
}

/* Store one code point as the on-key label: a UTF-8 sequence under Xft,
 * a single Latin-1 byte for the core font path. */
static void put_glyph(char *out, int cp)
{
#ifdef HAVE_XFT
    if (cp < 0x80) {
        out[0] = (char)cp; out[1] = '\0';
    } else if (cp < 0x800) {
        out[0] = (char)(0xc0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3f));
        out[2] = '\0';
    } else if (cp < 0x10000) {
        out[0] = (char)(0xe0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3f));
        out[2] = (char)(0x80 | (cp & 0x3f));
        out[3] = '\0';
    } else {
        out[0] = (char)(0xf0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3f));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3f));
        out[3] = (char)(0x80 | (cp & 0x3f));
        out[4] = '\0';
    }
#else
    out[0] = (char)cp;
    out[1] = '\0';
#endif
}

/* Build the keycap labels for one physical key from the live layout. */
static void make_label(App *a, const KeyDef *def, KeyState *st)
{
    KeySym k0, k1, k2;
    int g0, g1, g2;

    st->main[0] = st->shift[0] = st->alt[0] = '\0';
    st->centered = 1;

    /* Named keys (Esc, Shift, arrows, ...) keep their forced label. */
    if (def->fallback[0] != '\0') {
        snprintf(st->main, sizeof st->main, "%s", def->fallback);
        return;
    }
    if (st->kc == 0)
        return;

    k0 = XkbKeycodeToKeysym(a->dpy, st->kc, 0, 0);  /* base          */
    k1 = XkbKeycodeToKeysym(a->dpy, st->kc, 0, 1);  /* shift         */
    k2 = XkbKeycodeToKeysym(a->dpy, st->kc, 0, 2);  /* AltGr (lvl 3) */
    g0 = glyph_for_keysym(k0);
    g1 = glyph_for_keysym(k1);
    g2 = glyph_for_keysym(k2);

    /* AltGr symbol, if it is a distinct drawable glyph. */
    if (g2 && g2 != g0 && g2 != g1)
        put_glyph(st->alt, g2);

    if (g0 == 0) {
        /* No printable base glyph: fall back to the keysym's name,
         * trimming the noisy "dead_" prefix so it has a chance to fit. */
        const char *s = XKeysymToString(k0);
        if (!s) s = "?";
        if (strncmp(s, "dead_", 5) == 0) s += 5;
        snprintf(st->main, sizeof st->main, "%s", s);
        return;
    }

    if (g1 && latin1_lower(g1) == g0 && g1 != g0) {
        /* Letter key: just the uppercase form, centred (e.g. A, Ü). */
        put_glyph(st->main, g1);
    } else if (g1 && g1 != g0) {
        /* Two distinct symbols: base bottom-left, shifted top-left. */
        put_glyph(st->main, g0);
        put_glyph(st->shift, g1);
        st->centered = 0;
    } else {
        put_glyph(st->main, g0);
    }
}

static void resolve_keys(App *a)
{
    XkbDescPtr xkb;
    int i;

    xkb = XkbGetMap(a->dpy, 0, XkbUseCoreKbd);
    if (xkb)
        XkbGetNames(a->dpy, XkbKeyNamesMask, xkb);

    for (i = 0; i < NKEYS; i++) {
        a->keys[i].kc = keycode_for_name(xkb, layout[i].xkb);
        make_label(a, &layout[i], &a->keys[i]);
    }
    if (xkb)
        XkbFreeKeyboard(xkb, XkbKeyNamesMask, True);
}

static int index_for_keycode(App *a, KeyCode kc)
{
    int i;
    for (i = 0; i < NKEYS; i++)
        if (a->keys[i].kc == kc)
            return i;
    return -1;
}

/* --- rendering ----------------------------------------------------- */

static void ensure_buffer(App *a, int w, int h)
{
    if (a->buf && a->buf_w == w && a->buf_h == h)
        return;
    if (a->buf_pic) XRenderFreePicture(a->dpy, a->buf_pic);
    if (a->buf)     XFreePixmap(a->dpy, a->buf);

    a->buf = XCreatePixmap(a->dpy, a->win, w, h, a->depth);
    a->buf_pic = XRenderCreatePicture(a->dpy, a->buf, a->fmt, 0, NULL);
    a->buf_w = w;
    a->buf_h = h;
#ifdef HAVE_XFT
    if (a->xft)
        XftDrawChange(a->xft, a->buf);
    else
        a->xft = XftDrawCreate(a->dpy, a->buf, a->visual, a->cmap);
#endif
}

/* --- backend-neutral text primitives ------------------------------- */
/* The keyboard and key faces are always Xrender; only the glyph drawing
 * differs between the core-font and Xft builds, so it is funnelled here. */

typedef enum { F_MAIN, F_SMALL } Fsel;
typedef enum { INK_DARK, INK_LIGHT } Ink;

#ifdef HAVE_XFT
static int  t_width(App *a, Fsel f, const char *s)
{
    XGlyphInfo gi;
    XftFont *xf = (f == F_MAIN) ? a->xfont : a->xsmall;
    XftTextExtentsUtf8(a->dpy, xf, (const FcChar8 *)s, (int)strlen(s), &gi);
    return gi.xOff;
}
static int t_ascent (App *a, Fsel f) { return (f==F_MAIN?a->xfont:a->xsmall)->ascent; }
static int t_descent(App *a, Fsel f) { return (f==F_MAIN?a->xfont:a->xsmall)->descent; }
static void t_draw(App *a, Fsel f, Ink ink, int x, int baseline, const char *s)
{
    XftFont  *xf = (f == F_MAIN) ? a->xfont : a->xsmall;
    XftColor *c  = (ink == INK_DARK) ? &a->xdark : &a->xlight;
    if (s[0] == '\0') return;
    XftDrawStringUtf8(a->xft, c, xf, x, baseline,
                      (const FcChar8 *)s, (int)strlen(s));
}
#else
static int  t_width(App *a, Fsel f, const char *s)
{ return XTextWidth(f==F_MAIN?a->font:a->small, s, (int)strlen(s)); }
static int t_ascent (App *a, Fsel f) { return (f==F_MAIN?a->font:a->small)->ascent; }
static int t_descent(App *a, Fsel f) { return (f==F_MAIN?a->font:a->small)->descent; }
static void t_draw(App *a, Fsel f, Ink ink, int x, int baseline, const char *s)
{
    if (s[0] == '\0') return;
    XSetFont(a->dpy, a->text_gc, (f==F_MAIN?a->font:a->small)->fid);
    XSetForeground(a->dpy, a->text_gc,
        ink==INK_DARK ? BlackPixel(a->dpy,a->screen) : WhitePixel(a->dpy,a->screen));
    XDrawString(a->dpy, a->buf, a->text_gc, x, baseline, s, (int)strlen(s));
}
#endif

/* centre a string within a box */
static void draw_centered(App *a, Fsel f, Ink ink,
                          int bx, int by, int bw, int bh, const char *s)
{
    int tw;
    if (s[0] == '\0')
        return;
    tw = t_width(a, f, s);
    t_draw(a, f, ink, bx + (bw - tw) / 2,
           by + (bh + t_ascent(a, f) - t_descent(a, f)) / 2, s);
}

/* render the keycap legends for one key within its box */
static void draw_keycap(App *a, const KeyState *st, int x, int y, int w, int h)
{
    int pad = 3;

    if (st->centered) {
        draw_centered(a, F_MAIN, INK_DARK, x, y, w, h, st->main);
    } else {
        /* shifted symbol top-left, base glyph bottom-left */
        t_draw(a, F_SMALL, INK_DARK, x + pad,
               y + pad + t_ascent(a, F_SMALL), st->shift);
        t_draw(a, F_MAIN, INK_DARK, x + pad,
               y + h - pad - t_descent(a, F_MAIN), st->main);
    }
    if (st->alt[0]) {
        int tw = t_width(a, F_SMALL, st->alt);
        t_draw(a, F_SMALL, INK_DARK, x + w - pad - tw,
               y + h - pad - t_descent(a, F_SMALL), st->alt);
    }
}

static void redraw(App *a)
{
    XWindowAttributes wa;
    int W, H, margin = 14, statush = 30;
    float scale, units_w, units_h;
    int kx, ky, i, ndown = 0;
    char status[256];

    XGetWindowAttributes(a->dpy, a->win, &wa);
    W = wa.width;
    H = wa.height;
    ensure_buffer(a, W, H);

    kbd_extent(&units_w, &units_h);

    /* scale to fit, leaving room for the status bar, then centre the
     * board so any slack is shared between the sides rather than dumped
     * on the right */
    {
        float sw = (W - 2 * margin) / units_w;
        float sh = (H - 2 * margin - statush) / units_h;
        scale = sw < sh ? sw : sh;
        if (scale < 8) scale = 8;
    }

    /* background */
    fill(a, rgb(24, 36, 40), 0, 0, W, H);

    kx = (W - (int)(units_w * scale)) / 2;
    ky = (H - statush - (int)(units_h * scale)) / 2;
    if (kx < margin) kx = margin;
    if (ky < margin) ky = margin;

    for (i = 0; i < NKEYS; i++) {
        const KeyDef *d = &layout[i];
        KeyState *st = &a->keys[i];
        int x = kx + (int)(d->x * scale);
        int y = ky + (int)(d->y * scale);
        int w = (int)(d->w * scale) - 2;
        int h = (int)(d->h * scale) - 2;
        XRenderColor face, top, bot;

        if (st->kc == 0) {
            face = rgb(40, 50, 54);          /* absent on this keyboard */
        } else if (st->down) {
            face = (i == a->last_down) ? rgb(120, 255, 140)
                                       : rgb(70, 200, 90);   /* held */
        } else if (i == a->last_up) {
            face = rgb(235, 170, 60);        /* most recently released  */
        } else if (st->ever) {
            face = rgb(70, 110, 150);        /* touched earlier         */
        } else {
            face = rgb(205, 200, 185);       /* untouched, retro beige  */
        }

        /* simple bevel */
        top = rgb(255, 255, 255);
        bot = rgb(0, 0, 0);
        fill(a, bot, x, y, w, h);
        fill(a, top, x, y, w - 2, h - 2);
        fill(a, face, x + 1, y + 1, w - 3, h - 3);

        if (st->down) ndown++;
    }

    /* key legends, drawn straight onto the buffer */
    for (i = 0; i < NKEYS; i++) {
        const KeyDef *d = &layout[i];
        int x = kx + (int)(d->x * scale);
        int y = ky + (int)(d->y * scale);
        int w = (int)(d->w * scale) - 2;
        int h = (int)(d->h * scale) - 2;
        draw_keycap(a, &a->keys[i], x, y, w, h);
    }

    /* status line */
    {
        const char *ld = (a->last_down >= 0) ? a->keys[a->last_down].main : "-";
        const char *lu = (a->last_up   >= 0) ? a->keys[a->last_up].main   : "-";
        if (a->last_down >= 0 && ld[0] == '\0') ld = layout[a->last_down].xkb;
        if (a->last_up   >= 0 && lu[0] == '\0') lu = layout[a->last_up].xkb;
        snprintf(status, sizeof status,
                 "down now: %d    last down: %s    last up: %s",
                 ndown, ld, lu);
        t_draw(a, F_MAIN, INK_LIGHT, margin, H - 10, status);
    }

    XCopyArea(a->dpy, a->buf, a->win, a->text_gc, 0, 0, W, H, 0, 0);
    XFlush(a->dpy);
}

/* --- setup --------------------------------------------------------- */

#ifdef HAVE_XFT
/* Xft path: scalable fonts by name; full Unicode coverage. */
static int setup_fonts(App *a)
{
    XRenderColor dark = { 0, 0, 0, 0xffff };
    XRenderColor light = { 0xffff, 0xffff, 0xffff, 0xffff };
    a->xfont  = XftFontOpen(a->dpy, a->screen,
                            XFT_FAMILY, XftTypeString, "monospace",
                            XFT_PIXEL_SIZE, XftTypeInteger, 14, NULL);
    a->xsmall = XftFontOpen(a->dpy, a->screen,
                            XFT_FAMILY, XftTypeString, "monospace",
                            XFT_PIXEL_SIZE, XftTypeInteger, 9, NULL);
    if (!a->xfont || !a->xsmall)
        return 0;
    XftColorAllocValue(a->dpy, a->visual, a->cmap, &dark,  &a->xdark);
    XftColorAllocValue(a->dpy, a->visual, a->cmap, &light, &a->xlight);
    return 1;
}
static void free_fonts(App *a)
{
    XftColorFree(a->dpy, a->visual, a->cmap, &a->xdark);
    XftColorFree(a->dpy, a->visual, a->cmap, &a->xlight);
    if (a->xft)    XftDrawDestroy(a->xft);
    if (a->xfont)  XftFontClose(a->dpy, a->xfont);
    if (a->xsmall) XftFontClose(a->dpy, a->xsmall);
}
#else
static XFontStruct *load_font(Display *dpy, const char **names)
{
    int i;
    for (i = 0; names[i]; i++) {
        XFontStruct *f = XLoadQueryFont(dpy, names[i]);
        if (f)
            return f;
    }
    return NULL;
}

/* ISO-8859-1 fonts preferred so Latin-1 glyphs (Ö, µ, ²...) render. */
static const char *main_font_names[] = {
    "-misc-fixed-medium-r-normal--13-*-*-*-*-*-iso8859-1",
    "9x15", "fixed", "*", NULL
};
static const char *small_font_names[] = {
    "-misc-fixed-medium-r-normal--10-*-*-*-*-*-iso8859-1",
    "5x8", "6x10", "fixed", "*", NULL
};

static int setup_fonts(App *a)
{
    a->font  = load_font(a->dpy, main_font_names);
    a->small = load_font(a->dpy, small_font_names);
    return a->font && a->small;
}
static void free_fonts(App *a)
{
    if (a->font)  XFreeFont(a->dpy, a->font);
    if (a->small) XFreeFont(a->dpy, a->small);
}
#endif

int main(void)
{
    App a;
    int xkb_major = XkbMajorVersion, xkb_minor = XkbMinorVersion;
    int opcode, event, error;
    XSetWindowAttributes swa;

    memset(&a, 0, sizeof a);
    a.last_down = a.last_up = -1;

    a.dpy = XOpenDisplay(NULL);
    if (!a.dpy) {
        fprintf(stderr, "xkeyboardtest: cannot open display '%s'\n",
                XDisplayName(NULL));
        return 1;
    }

    if (!XkbQueryExtension(a.dpy, &opcode, &event, &error,
                           &xkb_major, &xkb_minor)) {
        fprintf(stderr, "xkeyboardtest: server lacks the XKB extension\n");
        return 1;
    }
    /* one event per physical press/release, not a storm of auto-repeats */
    XkbSetDetectableAutoRepeat(a.dpy, True, NULL);

    a.screen = DefaultScreen(a.dpy);
    a.visual = DefaultVisual(a.dpy, a.screen);
    a.depth  = DefaultDepth(a.dpy, a.screen);
    a.cmap   = DefaultColormap(a.dpy, a.screen);
    a.fmt    = XRenderFindVisualFormat(a.dpy, a.visual);
    if (!a.fmt) {
        fprintf(stderr, "xkeyboardtest: no Xrender format for default visual\n");
        return 1;
    }

    swa.background_pixel = BlackPixel(a.dpy, a.screen);
    swa.event_mask = KeyPressMask | KeyReleaseMask | ExposureMask |
                     StructureNotifyMask;
    a.win = XCreateWindow(a.dpy, RootWindow(a.dpy, a.screen),
                          0, 0, 1100, 340, 0, a.depth, InputOutput,
                          a.visual, CWBackPixel | CWEventMask, &swa);

    XStoreName(a.dpy, a.win, "xkeyboardtest");
    a.wm_delete = XInternAtom(a.dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(a.dpy, a.win, &a.wm_delete, 1);

    a.text_gc = XCreateGC(a.dpy, a.win, 0, NULL);
    if (!setup_fonts(&a)) {
        fprintf(stderr, "xkeyboardtest: could not load any font\n");
        return 1;
    }

    resolve_keys(&a);

    XMapWindow(a.dpy, a.win);

    for (;;) {
        XEvent ev;
        XNextEvent(a.dpy, &ev);
        switch (ev.type) {
        case Expose:
            if (ev.xexpose.count == 0)
                redraw(&a);
            break;
        case ConfigureNotify:
            redraw(&a);
            break;
        case KeyPress: {
            int idx = index_for_keycode(&a, ev.xkey.keycode);
            if (idx >= 0) {
                a.keys[idx].down = 1;
                a.keys[idx].ever = 1;
                a.last_down = idx;
            }
            /* Esc quits when it is the only modifier-free way out */
            if (XkbKeycodeToKeysym(a.dpy, ev.xkey.keycode, 0, 0) == XK_Escape
                && (ev.xkey.state & ControlMask))
                goto done;
            redraw(&a);
            break;
        }
        case KeyRelease: {
            int idx = index_for_keycode(&a, ev.xkey.keycode);
            if (idx >= 0) {
                a.keys[idx].down = 0;
                a.last_up = idx;
            }
            redraw(&a);
            break;
        }
        case MappingNotify:
            XRefreshKeyboardMapping(&ev.xmapping);
            resolve_keys(&a);
            redraw(&a);
            break;
        case ClientMessage:
            if ((Atom)ev.xclient.data.l[0] == a.wm_delete)
                goto done;
            break;
        }
    }

done:
    free_fonts(&a);
    if (a.buf_pic) XRenderFreePicture(a.dpy, a.buf_pic);
    if (a.buf)     XFreePixmap(a.dpy, a.buf);
    XFreeGC(a.dpy, a.text_gc);
    XDestroyWindow(a.dpy, a.win);
    XCloseDisplay(a.dpy);
    return 0;
}
