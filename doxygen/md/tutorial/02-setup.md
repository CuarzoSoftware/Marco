# 2. The First Window {#marco_tutorial_02_page}

Create a folder with these two files:

**meson.build**

```meson
project('icon-browser', 'cpp', default_options: ['cpp_std=c++20', 'warning_level=2'])

executable(
    'icon-browser',
    sources: [
        'src/main.cpp',
    ],
    dependencies: [
        dependency('cz-marco'),
    ])
```

**src/main.cpp**

```cpp
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/AKTheme.h>

using namespace CZ;

int main()
{
    // Connects to the compositor
    auto app { MApp::Make() };

    if (!app)
        return 1;

    app->setAppId("org.example.IconBrowser");

    // A window with a text in the middle
    MToplevel window;
    window.setTitle("Icon Browser");
    window.setColor(AKTheme::WindowBackground);
    window.layout().setWidth(600.f);
    window.layout().setHeight(400.f);
    window.layout().setAlignItems(YGAlignCenter);
    window.layout().setJustifyContent(YGJustifyCenter);

    AKText text { "Hello!", &window };
    text.setFontSize(32.f);

    // Quit when it's closed
    window.onMappedChanged.subscribe(&window, [&]{
        if (!window.mapped())
            app->exit();
    });

    window.setMapped(true);

    // Waits for events and handles them, until app->exit() is called
    return app->run();
}
```

- CZ::MApp is the app: there's only one, and it must exist before any window.
- The **app id** identifies it in the desktop. It's usually a domain name backwards.
- CZ::AKText is a child of the window. It's in the middle because the window centers its children.
- CZ::AKTheme has the colors of the system. They change on their own between light and dark modes.

Build it and run it:

```bash
$ meson setup build
$ meson compile -C build
$ ./build/icon-browser
```

![A window that says hello](https://i.imgur.com/Z4AEQEp.png)

It can't be moved and has no close button, because nothing in it does that yet. To quit, press
**Ctrl + C** in the terminal.

From now on, after each change, only repeat the last two commands.

> Doesn't it start? Read the messages in the terminal and see @ref troubleshooting_page.

Next: @ref marco_tutorial_03_page
