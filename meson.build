project(
    'cz-marco',
    'c','cpp',
    version : '0.1.0',
    meson_version: '>= 0.60.0',
    default_options: [
        'warning_level=2',
        'buildtype=release',
        'cpp_std=c++20'])

NAME='Marco'
VERSION_MAJOR = meson.project_version().split('.')[0]
VERSION_MINOR = meson.project_version().split('.')[1]
VERSION_PATCH = meson.project_version().split('.')[2]
VERSION_BUILD = run_command('cat', './BUILD', check : false).stdout()
HEADERS_INSTALL_PATH = join_paths(get_option('prefix'), get_option('includedir'), 'CZ/', NAME)
CONF_FILE_NAME = 'CZ' + NAME + 'Version.h'

conf = configuration_data()
conf.set('VERSION_MAJOR', VERSION_MAJOR)
conf.set('VERSION_MINOR', VERSION_MINOR)
conf.set('VERSION_PATCH', VERSION_PATCH)
conf_file = configure_file(
    input : 'src/CZ/' + NAME + '/' + CONF_FILE_NAME +'.in',
    output : CONF_FILE_NAME,
    configuration : conf)

install_data(
    conf_file,
    install_dir: HEADERS_INSTALL_PATH)

# -------------- DEPENDENCIES --------------

cpp                 = meson.get_compiler('cpp')
pkg                 = import('pkgconfig')
cz_core_dep         = dependency('cz-core', fallback:['cz-core', 'cz_core_dep'])
cz_skia_dep         = dependency('cz-skia', fallback:['cz-skia', 'cz_skia_dep'], include_type: 'system')
cz_ream_dep         = dependency('cz-ream', fallback:['cz-ream', 'cz_ream_dep'])
cz_kay_dep          = dependency('cz-kay', fallback:['cz-kay', 'cz_kay_dep'])
wayland_client_dep  = dependency('wayland-client')
wayland_cursor_dep  = dependency('wayland-cursor')
xkbcommon_dep       = dependency('xkbcommon')
yoga_dep            = dependency('cz-yoga', fallback:['cz-yoga', 'cz_yoga_dep'])
cz_heaven_client_dep = dependency('cz-heaven-client', fallback:['cz-heaven', 'cz_heaven_client_dep'])

deps = [
  cz_core_dep,
  cz_skia_dep,
  cz_ream_dep,
  cz_kay_dep,

  wayland_client_dep,
  wayland_cursor_dep,

  xkbcommon_dep,
  yoga_dep,
  cz_heaven_client_dep
]

# -------------- SOURCES --------------

header_dirs = [
  ['./src/CZ/Marco', ''],
  ['./src/CZ/Marco/Private', 'Private'],
  ['./src/CZ/Marco/Roles', 'Roles'],
  ['./src/CZ/Marco/Nodes', 'Nodes'],
  ['./src/CZ/Marco/Extensions', 'Extensions'],
  ['./src/CZ/Marco/Protocols/Viewporter', 'Protocols/Viewporter'],
  ['./src/CZ/Marco/Protocols/LvrBackgroundBlur', 'Protocols/LvrBackgroundBlur'],
  ['./src/CZ/Marco/Protocols/LvrInvisibleRegion', 'Protocols/LvrInvisibleRegion'],
  ['./src/CZ/Marco/Protocols/LvrSvgPath', 'Protocols/LvrSvgPath'],
  ['./src/CZ/Marco/Protocols/Wayland', 'Protocols/Wayland'],
  ['./src/CZ/Marco/Protocols/WlrLayerShell', 'Protocols/WlrLayerShell'],
  ['./src/CZ/Marco/Protocols/XdgShell', 'Protocols/XdgShell'],
  ['./src/CZ/Marco/Protocols/XdgDecoration', 'Protocols/XdgDecoration'],
  ['./src/CZ/Marco/Protocols/CursorShape', 'Protocols/CursorShape'],
  ['./src/CZ/Marco/Protocols/Tablet', 'Protocols/Tablet'],
  ['./src/CZ/Marco/Protocols/WlrForeignToplevel', 'Protocols/WlrForeignToplevel'],
  ['./src/CZ/Marco/Protocols/LvrPrivateHandle', 'Protocols/LvrPrivateHandle'],
  ['./src/CZ/Marco/Protocols/ImageCapture', 'Protocols/ImageCapture'],
  ['./src/CZ/Marco/Protocols/SessionLock', 'Protocols/SessionLock'],
  ['./src/CZ/Marco/Protocols/WlrOutputManagement', 'Protocols/WlrOutputManagement'],
  ['./src/CZ/Marco/Protocols/XdgOutput', 'Protocols/XdgOutput'],
  ['./src/CZ/Marco/Protocols/XdgActivation', 'Protocols/XdgActivation'],
  ['./src/CZ/Marco/Protocols/XdgForeign', 'Protocols/XdgForeign'],
  ['./src/CZ/Marco/Protocols/PointerGestures', 'Protocols/PointerGestures'],
  ['./src/CZ/Marco/Protocols/TextInput', 'Protocols/TextInput'],
  ['./src/CZ/Marco/Protocols/InputMethod', 'Protocols/InputMethod'],
]

foreach header_dir : header_dirs
    header_files = run_command('find', header_dir[0], '-type', 'f', '-name', '*.h', '-maxdepth', '1', check : false).stdout().strip().split('\n')
    install_headers(header_files, install_dir : join_paths(HEADERS_INSTALL_PATH, header_dir[1]))
endforeach

# -------------- LIBRARY --------------

cz_marco = library(
    'cz-marco',
    sources : run_command('find', 'src/CZ', '-type', 'f', '-name', '*[.cpp,.c,.h]', check : false).stdout().strip().split('\n'),
    include_directories : ['src', 'src/CZ'],
    dependencies : deps,
    soversion: VERSION_MAJOR,
    install : true)

# 'src'          -> <CZ/Marco/...>
# 'src/CZ'       -> <Marco/...>
# 'src/CZ/Marco' -> <Roles/...>, <Nodes/...>, ...
cz_marco_dep = declare_dependency(
    dependencies: deps,
    include_directories : ['src', 'src/CZ', 'src/CZ/Marco'],
    link_with : cz_marco)

pkg.generate(
    cz_marco,
    name: 'cz-marco',
    description: 'C++ library for building Wayland applications.',
    version: meson.project_version(),
    filebase: 'cz-marco',
    subdirs: 'CZ/',
    libraries: deps)

# -------------- EXAMPLES --------------

if get_option('build_examples')
    # Only the examples use XDGKit
    cz_xdgkit_dep = dependency('cz-xdgkit', fallback:['cz-xdgkit', 'cz_xdgkit_dep'])

    subdir('src/examples/cz-marco-toplevel')
#    subdir('src/examples/cz-marco-toplevel-custom-csd')
    subdir('src/examples/cz-marco-subsurfaces')
    subdir('src/examples/cz-marco-layer-shell')
    subdir('src/examples/cz-marco-popup')
endif
