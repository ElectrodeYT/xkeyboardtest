# xkeyboardtest

A tiny graphical X keyboard tester. It draws a PC keyboard whose key
labels are taken from the *current* XKB layout, so a German QWERTZ box
shows its umlauts and a French AZERTY box shows its own letters in the
same physical slots. Each keycap mimics a real one: the main glyph, the
shifted symbol small in the top-left, and the AltGr symbol small in the
bottom-right.

As you type it visualises four things at once: which keys have ever been
pressed this session, which are held down right now, the last key that
went down, and the last key that came up. A status line at the bottom
echoes the current held-count and the last down/up keys.

It is deliberately built with nothing but Xorg libraries — Xlib (which
carries the XKB extension), Xrender for the key faces, and a core X11
font for the text — both for portability to old UNIX machines and for
the retro look. Optionally it can be built against Xft for full Unicode
text (e.g. the Euro sign), at the cost of pulling in fontconfig and
freetype.

The window-manager close button or `Ctrl+Esc` quits.

## Building

Requires a C compiler, [Meson](https://mesonbuild.com/) and the Xorg
development headers for `x11`, `xrender` and `xext` (and, optionally,
`xft`).

```sh
meson setup build
meson compile -C build
./build/xkeyboardtest
```

The text backend is chosen at configure time:

| `-Dxft=` | Result |
| -------- | ------ |
| `auto` (default) | Use Xft if it is available, otherwise the core font. |
| `enabled` | Require Xft — full Unicode text. |
| `disabled` | Force the pure-Xorg core-font path (Latin-1 only). |

```sh
meson setup build -Dxft=disabled    # pure Xorg
```

## AI Usage Disclaimer

This was basically vibe-coded because I needed something to test keyboard code
in my SVR4 project (and probably future things as well), and I couldn't drum
togehter the motivation to write it myself. I'm pretty sure I mostly understand
the code (which is why I'm even pushing it anywhere), but be warned, it wasn't
really written by me (thus the 0BSD licence).

Don't expect updates or anything unless something breaks for me.
