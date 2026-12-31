# 11. Installing It, and Where to Go Next {#marco_tutorial_11_page}

Launchers and docks find the apps by their **desktop entry**, a text file with the app id as its name:

**org.example.IconBrowser.desktop**

```ini
[Desktop Entry]
Type=Application
Name=Icon Browser
Comment=Shows the icons of the installed themes
Exec=icon-browser
Icon=preferences-desktop-theme
Categories=Utility;
```

Install it with the executable, in **meson.build**:

**meson.build**

```meson
        dependency('cz-asset-broker'),
    ],
    install: true)

install_data(
    'org.example.IconBrowser.desktop',
    install_dir: get_option('datadir') / 'applications')
```

```bash
$ meson compile -C build
$ sudo meson install -C build
```

The app is now in the launcher. To remove it, run `sudo ninja -C build uninstall`.

## Ideas to Continue

From easier to harder:

| Idea | Where to look |
|---|---|
| Copy the picture of an icon, not only its name | CZ::AKClipboard |
| A slider for the size of the icons | CZ::AKSlider |
| Open the file of an icon with another app | CZ::XDGDesktopEntry |
| Select several icons, and drag them together | `m_selected`, `m_dragUri` |
| Drop a folder on the window to see its icons | CZ::MSurface::onDNDDrop |
| Install a theme from a file | CZ::MFileChooser |

These apps are made with the same classes, so their code should look familiar:

- [Settings](https://github.com/CuarzoSoftware/Settings): forms, switches and lists.
- [Retina](https://github.com/CuarzoSoftware/Retina): a viewer of images and PDFs.
- [Desk](https://github.com/CuarzoSoftware/Desk): the desktop and the file manager. It receives the icons
  you drag.

All the components are in @ref module_kay "Kay" and @ref module_marco "Marco". To learn how the other side
works, the desktop that shows these windows, follow @ref tutorial_page.
