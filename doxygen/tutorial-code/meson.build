project('icon-browser', 'cpp', default_options: ['cpp_std=c++20', 'warning_level=2'])

executable(
    'icon-browser',
    sources: [
        'src/main.cpp',
        'src/Window.cpp',
        'src/Themes.cpp',
        'src/IconCell.cpp',
        'src/Preview.cpp',
    ],
    dependencies: [
        dependency('cz-marco'),
        dependency('cz-xdgkit'),
        dependency('cz-asset-broker'),
    ],
    install: true)

install_data(
    'org.example.IconBrowser.desktop',
    install_dir: get_option('datadir') / 'applications')
