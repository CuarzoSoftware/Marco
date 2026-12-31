# Tutorial: Build an App with Marco {#marco_tutorial_page}

This tutorial builds a desktop app from scratch with @ref module_marco "Marco" and
@ref module_kay "Kay". You don't need to know anything about them, or about Wayland, only C++.

![The finished app](https://i.imgur.com/aKMZKIq.jpg)

## The Goal

At the end you'll have an **icon browser**, about 600 lines long, that can:

- List the **icon themes** installed in the system in a sidebar.
- Show their icons in a **grid**, fast even with 10,000 of them, and **search** by name.
- Select icons with the mouse or the arrow keys.
- **Drag** an icon to the desktop, or to another app, to copy its file.
- Show its menus in the desktop's **menu bar**, with keyboard shortcuts and context menus.
- Open a second window with a large **preview**.
- Follow the light and dark modes of the system.

## Chapters

Each chapter ends with an app that works, so you can stop and play with it at any point.

| Chapter | What you get |
|---|---|
| @subpage marco_tutorial_01_page | The few concepts everything else is built on |
| @subpage marco_tutorial_02_page | A window that says hello |
| @subpage marco_tutorial_03_page | A sidebar, a title and an empty content area |
| @subpage marco_tutorial_04_page | The list of themes |
| @subpage marco_tutorial_05_page | The icons |
| @subpage marco_tutorial_06_page | A search field |
| @subpage marco_tutorial_07_page | Selection with the mouse and the keyboard |
| @subpage marco_tutorial_08_page | Icons dragged to the desktop |
| @subpage marco_tutorial_09_page | Menu bar, context menu and shortcuts |
| @subpage marco_tutorial_10_page | Your own drawing, and a second window |
| @subpage marco_tutorial_11_page | The app in the launcher, and ideas to continue |

## Before Starting

Install the framework (see @ref building_page). The app runs in Wayland desktops, but the menu bar
needs the Cuarzo one: [Crystals](https://github.com/CuarzoSoftware/cz-crystals) and
[Firmament](https://github.com/CuarzoSoftware/Firmament).

The [finished project](https://github.com/CuarzoSoftware/Marco/tree/main/doxygen/tutorial-code) is in the Marco repository, in case you get lost.

Next: @ref marco_tutorial_01_page
