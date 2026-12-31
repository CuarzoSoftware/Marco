# The code of the Wayland protocols, made from their XML (cz-protocols) with wayland-scanner. Each
# header is included as <CZ/Marco/Protocols/NAME-client.h>

protocols_dir       = dependency('cz-protocols', fallback : ['cz-protocols', 'cz_protocols_dep']).get_variable('pkgdatadir')
wayland_scanner     = find_program(dependency('wayland-scanner', native : true).get_variable(pkgconfig : 'wayland_scanner'))
protocol_headers    = []
protocol_sources    = []

foreach name : [
    'cursor-shape-v1',
    'ext-foreign-toplevel-list-v1',
    'ext-image-capture-source-v1',
    'ext-image-copy-capture-v1',
    'ext-session-lock-v1',
    'input-method-unstable-v2',
    'lvr-background-blur',
    'lvr-invisible-region',
    'lvr-private-handle',
    'lvr-svg-path',
    'pointer-gestures-unstable-v1',
    'tablet-v2',
    'text-input-unstable-v3',
    'viewporter',
    'wlr-foreign-toplevel-management-unstable-v1',
    'wlr-layer-shell-unstable-v1',
    'wlr-output-management-unstable-v1',
    'xdg-activation-v1',
    'xdg-decoration-unstable-v1',
    'xdg-foreign-unstable-v2',
    'xdg-output-unstable-v1',
    'xdg-shell',
]
    protocol_headers += custom_target(name + '-client-header',
        input : protocols_dir / (name + '.xml'),
        output : name + '-client.h',
        command : [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
        install : true,
        install_dir : HEADERS_INSTALL_PATH / 'Protocols')
    protocol_sources += custom_target(name + '-code',
        input : protocols_dir / (name + '.xml'),
        output : name + '.c',
        command : [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'])
endforeach
