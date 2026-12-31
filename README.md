<img style="position:absolute;height:72px;margin:0px;padding:0;top:400px" height="72" src="doxygen/img/Logo.svg" alt="Marco's logo"/>
<p align="left">
  <a href="https://github.com/CuarzoSoftware/Marco/blob/main/LICENSE">
    <img src="https://img.shields.io/badge/license-LGPLv2.1-blue.svg" alt="Marco is released under the LGPLv2.1 license." />
  </a>
  <a href="https://github.com/CuarzoSoftware/Marco">
    <img src="https://img.shields.io/badge/version-0.1.0--alpha-brightgreen" alt="Current Marco version." />
  </a>
</p>

# Marco

> ⚠️ **Breaking API changes may happen until v0.1.0 is released.**

**Marco** is a C++ library for building Wayland applications. It uses [Kay](https://github.com/CuarzoSoftware/Kay) for their UIs.

Applications made with it include [Voyager](https://github.com/CuarzoSoftware/Voyager), [Shelf](https://github.com/CuarzoSoftware/Shelf), [Desk](https://github.com/CuarzoSoftware/Desk), [Firmament](https://github.com/CuarzoSoftware/Firmament), [Launchpad](https://github.com/CuarzoSoftware/Launchpad), [Gazette](https://github.com/CuarzoSoftware/Gazette), [Doorman](https://github.com/CuarzoSoftware/Doorman), [Settings](https://github.com/CuarzoSoftware/Settings), [Mail](https://github.com/CuarzoSoftware/Mail), [Calendar](https://github.com/CuarzoSoftware/Calendar), [Contacts](https://github.com/CuarzoSoftware/Contacts), [Reminders](https://github.com/CuarzoSoftware/Reminders), [Retina](https://github.com/CuarzoSoftware/Retina) and [Levels Pro](https://github.com/CuarzoSoftware/Levels-Pro).

### Links

- [📖 C++ API Documentation](https://cuarzosoftware.github.io/Cuarzo/)
- [🎓 Tutorial: Build an App with Marco](https://cuarzosoftware.github.io/Cuarzo/marco_tutorial_page.html)
- [📦 Downloads](https://github.com/CuarzoSoftware/Cuarzo)
- [⚙️ Environment Variables](https://cuarzosoftware.github.io/Cuarzo/environment_page.html)

### Features

* **Multiple Surface Types** – Windows, dialogs, popups, menus, tooltips, docks, lock screens and more (see the [table below](#supported-surface-types)).
* **Background Blur** – Vibrant windows, menus and sidebars that blur what's behind them, in compositors that support it (Louvre's `lvr-background-blur` protocol).
* **Window Decorations** – Server-side ones, or client-side with shadows, rounded corners and your own title bar.
* **Clipboard** – Copy and paste text or any other MIME type.
* **Drag & Drop** – Within the app and with others, with custom icons.
* **Input** – Pointer, keyboard, touch, touchpad gestures and graphics tablets.
* **Light and Dark Modes** – Follows the system's color scheme, live.
* **Global Menus** – Integrated with the desktop's menu bar through [Heaven](https://github.com/CuarzoSoftware/Heaven).
* **File Dialogs** – The desktop's own Open and Save dialogs, through the XDG desktop portal.
* **Multiple Screens** – Plugged and unplugged at any time, each with its own scale.
* **Shell Components** – List and control the windows of other apps, configure the screens and lock the session, to build docks, panels and other parts of a desktop.

### Supported Surface Types

| Class                 | Role                                      | What it is                                                              |
| --------------------- | ----------------------------------------- | ----------------------------------------------------------------------- |
| `MToplevel`           | `xdg_toplevel`                            | A window: maximized, fullscreen, minimized, with decorations and more   |
| `MDialog`             | `xdg_toplevel` (with a parent)            | A dialog attached to its parent window, like macOS's sheets and alerts  |
| `MPanelWindow`        | `xdg_toplevel`                            | A panel or editor: a blurred background and a title bar of its own      |
| `MPopup`              | `xdg_popup`                               | A popup positioned relative to a toplevel, another popup or a layer surface |
| `MMenu`               | `xdg_popup`                               | A popup menu with a blurred background and rounded corners              |
| `MPopover`            | `xdg_popup`                               | A panel of controls popping up from a button                            |
| `MTooltip`            | `xdg_popup`                               | A popup with a rounded caret pointing at its parent                     |
| `MHelpTag`            | `xdg_popup`                               | The tag shown over a control the pointer rests on (its name and key)    |
| `MSubsurface`         | `wl_subsurface`                           | A surface within another                                                |
| `MFlyingSurface`      | `wl_subsurface`                           | Something that flies, grows or bounces past a surface's edges           |
| `MLayerSurface`       | `zwlr_layer_surface_v1`                   | Shell components: docks, top bars, notifications, wallpapers...         |
| `MSessionLockSurface` | `ext_session_lock_surface_v1`             | A surface shown on a screen while the session is locked                 |
| `MDND`                | `wl_data_device` drag icon                | A drag & drop session started by the app, and its icon                  |
