project('xkeyboardtest', 'c',
  version : '0.1',
  default_options : ['warning_level=2', 'c_std=c99'])

cc = meson.get_compiler('c')

# Base dependencies are pure Xorg: Xlib (which contains the XKB
# extension), Xrender and Xext. They are enough for the default build,
# which draws labels with a core X11 font for portability to old UNIX
# boxes and a deliberately retro look.
deps = [
  dependency('x11'),
  dependency('xrender'),
  dependency('xext'),
]

c_args = []

# Optional Xft backend: gives full Unicode text (e.g. the Euro sign) at
# the cost of pulling in fontconfig + freetype. 'auto' uses it when
# available; build with -Dxft=disabled to force the pure-Xorg path, or
# -Dxft=enabled to require it.
xft = dependency('xft', required : get_option('xft'))
if xft.found()
  deps += xft
  c_args += '-DHAVE_XFT'
  message('text backend: Xft (Unicode)')
else
  message('text backend: core X11 font (pure Xorg, Latin-1)')
endif

executable('xkeyboardtest',
  'src/main.c',
  dependencies : deps,
  c_args : c_args,
  install : true)
