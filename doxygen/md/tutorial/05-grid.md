# 5. The Grid of Icons {#marco_tutorial_05_page}

## One Cell

First, a node that shows an icon and its name:

**src/IconCell.h**

```cpp
#pragma once

#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKText.h>

using namespace CZ;

// An icon of the grid, with its name below
class IconCell : public AKContainer
{
public:
    IconCell();
    void show(const std::string &theme, const std::string &icon);

private:
    AKImageFrame m_image { this };
    AKText m_name { "", this };
};
```

**src/IconCell.cpp**

```cpp
#include "IconCell.h"
#include "Themes.h"
#include <CZ/AK/AKTheme.h>
#include <CZ/AssetBroker/ABCore.h>

IconCell::IconCell()
{
    layout().setAlignItems(YGAlignCenter);
    layout().setJustifyContent(YGJustifyCenter);
    layout().setGap(YGGutterAll, 8.f);
    layout().setPadding(YGEdgeHorizontal, 4.f);

    m_image.layout().setWidth(48.f);
    m_image.layout().setHeight(48.f);
    m_name.setFontSize(11.f);
    m_name.setTruncates(true);
    m_name.layout().setMaxWidthPercent(100.f);
}

void IconCell::show(const std::string &theme, const std::string &icon)
{
    m_name.setText(icon);
    m_image.setAsyncImageProvider(ABCore::AsyncIconProvider(Themes::Key(theme, icon)));
}
```

Reading an icon from the disk takes a moment, and the window can't respond meanwhile.
@ref module_asset_broker "AssetBroker" does it in another thread and keeps the result in memory, in case
it's needed again. `AsyncIconProvider()` returns at once, and CZ::AKImageFrame shows the icon when it's ready.

What to load is described with a CZ::ABIconKey. Add this function to `Themes` to make one:

**src/Themes.h**

```cpp
// What to ask for to draw an icon of a theme
static ABIconKey Key(const std::string &id, const std::string &icon);
```

**src/Themes.cpp**

```cpp
ABIconKey Themes::Key(const std::string &id, const std::string &icon)
{
    ABIconKey key;
    key.names = { icon };
    key.themes = { id };
    return key;
}
```

## Thousands of Cells

Some themes have more than 10,000 icons. A node for each one would be slow and use a lot of memory, so
CZ::AKGridView only creates the cells in view and **reuses** them while scrolling. It needs two functions:

- `makeCell` creates an empty cell.
- `bindCell` fills it with the item at an index. It's called again each time a cell is reused.

In `Window`, add the grid at the end of the tree, and a shadow over it:

**src/Window.h**

```cpp
AKGridView m_grid { &m_content };
AKEdgeShadow m_headerShadow { CZEdgeBottom, &m_content };
```

Set it up in the constructor:

**src/Window.cpp**

```cpp
// The icons
m_grid.layout().setFlex(1.f);
m_grid.setCellSize({ 100.f, 100.f });
m_grid.setSpacing(4.f, 4.f);
m_grid.setContentPadding(16.f);

// Under the header, only while there are icons hidden behind it
m_headerShadow.setHeaderSize(MSidebar::HeaderHeight);
m_headerShadow.setStrength(0.6f);
m_headerShadow.showWhileScrolled(&m_grid);

m_grid.makeCell = []{ return std::make_unique<IconCell>(); };
m_grid.bindCell = [this](AKNode &cell, size_t index){
    static_cast<IconCell&>(cell).show(m_theme, m_icons[index]);
};
```

And tell it how many items there are, at the end of `showTheme()`:

**src/Window.cpp**

```cpp
m_grid.setItemCount(m_icons.size());
m_grid.setOffsetY(0.f); // Back to the top
```

These are the new `#include` lines of the files that already existed:

```cpp
// src/Themes.h
#include <CZ/AssetBroker/ABIconKey.h>

// src/Window.cpp
#include "IconCell.h"

// src/Window.h
#include <CZ/AK/Nodes/AKGridView.h>
```

In **meson.build**, add `'src/IconCell.cpp'` and `dependency('cz-asset-broker')`:

**meson.build**

```meson
sources: [
    'src/main.cpp',
    'src/Window.cpp',
    'src/Themes.cpp',
    'src/IconCell.cpp',
],
dependencies: [
    dependency('cz-marco'),
    dependency('cz-xdgkit'),
    dependency('cz-asset-broker'),
])
```

![The icons of a theme](https://i.imgur.com/grsSQTQ.png)

Try changing the size of the window: the number of columns follows it.

> A few icons may be blank: they use SVG features that aren't supported yet.

Next: @ref marco_tutorial_06_page
