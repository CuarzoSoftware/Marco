# 4. The Icon Themes {#marco_tutorial_04_page}

## Reading Them

Linux desktops install their icon themes in folders like `/usr/share/icons`. @ref module_xdgkit "XDGKit"
finds them and reads their files. This class asks it only what the app needs:

**src/Themes.h**

```cpp
#pragma once

#include <CZ/XDG/XDGKit.h>
#include <filesystem>
#include <string>
#include <vector>

using namespace CZ;

// The icon themes installed in the system
class Themes
{
public:
    struct Theme
    {
        std::string id;   // The name of its folder: "breeze-dark"
        std::string name; // What users see: "Breeze Dark"
    };

    std::vector<Theme> list();
    std::vector<std::string> icons(const std::string &id);

private:
    std::shared_ptr<XDGKit> m_kit { XDGKit::Make() };
};
```

**src/Themes.cpp**

```cpp
#include "Themes.h"
#include <CZ/XDG/XDGIconTheme.h>
#include <algorithm>
#include <set>

std::vector<Themes::Theme> Themes::list()
{
    std::vector<Theme> list;

    for (const auto &[id, theme] : m_kit->iconThemeManager().themes())
        if (!theme->hidden() && !theme->iconDirectories().empty()) // Without icons: a cursor theme
            list.push_back({ id, std::string(theme->displayName()) });

    std::sort(list.begin(), list.end(), [](const Theme &a, const Theme &b){ return a.name < b.name; });
    return list;
}

std::vector<std::string> Themes::icons(const std::string &id)
{
    // An icon can be in many directories (one per size): the set keeps each name once, sorted
    std::set<std::string> names;
    const auto &themes { m_kit->iconThemeManager().themes() };

    if (const auto it { themes.find(id) }; it != themes.end())
        for (const XDGIconDirectory &dir : it->second->iconDirectories())
            for (const auto &[name, icon] : dir.icons())
                names.emplace(name);

    return { names.begin(), names.end() };
}
```

There's nothing visual here. Keeping it apart from the window makes both easier to read.

## Showing Them

The sidebar gets a list, CZ::AKSidebarList. Add these members to `Window`:

**src/Window.h**

```cpp
void showTheme(const std::string &id);

Themes m_themes;
std::string m_theme;              // The one shown
std::vector<std::string> m_icons; // Its icons

AKSidebarList m_list { &m_sidebar.content };
```

Then, in the constructor, add a row per theme:

**src/Window.cpp**

```cpp
// One row per theme
m_list.layout().setFlex(1.f);
m_list.addSection("Icon Themes");

for (const Themes::Theme &theme : m_themes.list())
    m_list.addItem(theme.name, "palette", AKTheme::SystemBlue, theme.id);

m_list.onSelectionChanged.subscribe(this, [this](AKSidebarItem *item){
    if (item)
        showTheme(item->id);
});
```

The parameters of @ref CZ::AKSidebarList::addItem() "addItem()" are the text, an icon with its color, and
an id of your choice, to know later which one it is.

`onSelectionChanged` is a **signal**: the function is called each time the user chooses another row. The
first parameter of `subscribe()` is the owner of the subscription. When it's destroyed, the subscription
ends, so the function never uses a window that no longer exists.

At the end of the constructor, select the first theme. That also emits the signal:

**src/Window.cpp**

```cpp
// Start with the first theme
if (!m_list.items().empty())
    m_list.setSelectedItem(m_list.items().front());

void Window::showTheme(const std::string &id)
{
    m_theme = id;
    m_icons = m_themes.icons(id);
    m_title.setText(m_list.selectedItem()->label.text());
    m_subtitle.setText(std::to_string(m_icons.size()) + " icons");
}
```

These are the new `#include` lines of the files that already existed:

```cpp
// src/Window.h
#include "Themes.h"
#include <CZ/AK/Nodes/AKSidebarList.h>
```

Update **meson.build**, now with a second library:

**meson.build**

```meson
sources: [
    'src/main.cpp',
    'src/Window.cpp',
    'src/Themes.cpp',
],
dependencies: [
    dependency('cz-marco'),
    dependency('cz-xdgkit'),
])
```

![The list of themes](https://i.imgur.com/2HNjJrJ.png)

Next: @ref marco_tutorial_05_page
