project(
  'skippy-xd-em', 'c',
  version: files('version.txt'),
  meson_version: '>= 1.1.0',
  default_options: [
    'b_asneeded=true',
    'b_ndebug=if-release',
    'buildtype=release',
    'c_std=c99',
    'optimization=2',
    'prefix=/usr',
    'sysconfdir=/etc',
    'warning_level=1',
  ],
)

skippy_sources = [
  'src/clientwin.c',
  'src/config.c',
  'src/dlist.c',
  'src/focus.c',
  'src/fifo.c',
  'src/img-xlib.c',
  'src/img.c',
  'src/layout.c',
  'src/mainwin.c',
  'src/parse.c',
  'src/skippy.c',
  'src/tooltip.c',
  'src/wm.c',
]

# dependencies
cc = meson.get_compiler('c')
m_dep = cc.find_library('m')

# Fortify optimized release builds.
if get_option('optimization') not in ['0', 'plain']
  add_project_arguments('-D_FORTIFY_SOURCE=2', language: 'c')
endif
add_project_link_arguments(
  cc.get_supported_link_arguments('-Wl,-O1'),
  language: 'c',
)

if cc.get_id() == 'clang'
  add_project_arguments('-Wno-unused-function', language: 'c')
elif cc.get_id() == 'gcc'
  add_project_arguments('-Wno-unused-but-set-variable', language: 'c')
endif

x11_dep = dependency('x11')
xcomposite_dep = dependency('xcomposite')
xdamage_dep = dependency('xdamage')
xext_dep = dependency('xext')
xfixes_dep = dependency('xfixes')
xft_dep = dependency('xft')
xrender_dep = dependency('xrender')

# optional
giflib_dep = cc.find_library('libgif', required: get_option('skippy_gif'))
if giflib_dep.found()
  add_project_arguments('-DCFG_GIFLIB', language: 'c')
  add_project_dependencies(giflib_dep, language: 'c')
  skippy_sources += ['src/img-gif.c']
endif

libjpeg_dep = dependency('libjpeg', required: get_option('skippy_jpeg'))
if libjpeg_dep.found()
  add_project_arguments('-DCFG_JPEG', language: 'c')
  add_project_dependencies(libjpeg_dep, language: 'c')
  skippy_sources += ['src/img-jpeg.c']
endif

libpng_dep = dependency('libpng', required: get_option('skippy_png'))
zlib_dep = dependency('zlib', required: get_option('skippy_png'))
if libpng_dep.found() and zlib_dep.found()
  add_project_arguments('-DCFG_LIBPNG', language: 'c')
  add_project_dependencies([libpng_dep, zlib_dep], language: 'c')
  skippy_sources += ['src/img-png.c']
endif

xinerama_dep = dependency('xinerama', required: get_option('skippy_xinerama'))
if xinerama_dep.found()
  add_project_arguments('-DCFG_XINERAMA', language: 'c')
  add_project_dependencies(xinerama_dep, language: 'c')
endif

executable(
  meson.project_name(),
  sources: skippy_sources,
  dependencies: [
    m_dep,
    x11_dep,
    xcomposite_dep,
    xdamage_dep,
    xext_dep,
    xfixes_dep,
    xft_dep,
    xrender_dep,
  ],
  c_args: [ '-DSKIPPYXDEM_VERSION="' + meson.project_version() + '"' ],
  install: true,
)

core_tests = executable(
  'test-core',
  sources: [
    'tests/test_core.c',
    'src/fifo.c',
    'src/parse.c',
  ],
  include_directories: include_directories('.'),
  c_args: ['-UNDEBUG'],
)
test('core', core_tests)

config_tests = executable(
  'test-config',
  sources: [
    'tests/test_config.c',
    'src/config.c',
    'src/dlist.c',
  ],
  include_directories: include_directories('.'),
  dependencies: [x11_dep, xcomposite_dep, xdamage_dep, xext_dep,
                 xfixes_dep, xft_dep, xrender_dep],
  c_args: [
    '-UNDEBUG',
    '-DSAMPLE_CONFIG_PATH="' + (meson.project_source_root() / 'skippy-xd-em.rc') + '"',
  ],
)
test('config', config_tests)

dlist_tests = executable(
  'test-dlist',
  sources: [
    'tests/test_dlist.c',
    'src/dlist.c',
  ],
  include_directories: include_directories('.'),
  dependencies: [x11_dep, xcomposite_dep, xdamage_dep, xext_dep,
                 xfixes_dep, xft_dep, xrender_dep],
  c_args: [
    '-UNDEBUG',
    '-DSAMPLE_CONFIG_PATH="' + (meson.project_source_root() / 'skippy-xd-em.rc') + '"',
  ],
)
test('dlist', dlist_tests)

install_data(
  sources: ['skippy-xd-em.rc'],
  rename: ['skippy-xd-em.rc'],
  install_dir: get_option('sysconfdir') / 'xdg',
)

configure_file(
  input: 'skippy-xd-em.1.in',
  output: 'skippy-xd-em.1',
  configuration: {
    'VERSION': meson.project_version(),
  },
  install: true,
  install_dir: get_option('mandir') / 'man1',
)
