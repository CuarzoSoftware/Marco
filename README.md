# Marco

<p align="left">
  <a href="https://github.com/CuarzoSoftware/Marco/blob/main/LICENSE">
    <img src="https://img.shields.io/badge/license-LGPLv2.1-blue.svg" alt="Marco is released under the LGPLv2.1 license." />
  </a>
  <a href="https://github.com/CuarzoSoftware/Marco">
    <img src="https://img.shields.io/badge/version-0.1.0-brightgreen" alt="Current Marco version." />
  </a>
</p>

> This project is part of the [Cuarzo Framework](https://cuarzosoftware.github.io/CuarzoSoftware/). Follow the instructions there to build and install it.

**Marco** is a C++ library for building Wayland applications, built on [Kay](https://github.com/CuarzoSoftware/Kay).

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
