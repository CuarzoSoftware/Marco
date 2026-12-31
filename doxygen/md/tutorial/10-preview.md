# 10. Drawing and a Second Window {#marco_tutorial_10_page}

The last feature is a large preview, over squares like those image editors use to show what's transparent.
No component draws them, so this chapter makes one.

**src/Preview.h**

```cpp
#pragma once

#include <CZ/Marco/Roles/MPanelWindow.h>
#include <CZ/AK/Nodes/AKCanvas.h>
#include <CZ/AK/Nodes/AKImageFrame.h>

using namespace CZ;

// Squares of two grays, like image editors show what's transparent
class Checkerboard : public AKCanvas
{
public:
    using AKCanvas::AKCanvas;

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override;
};

// A window with a big picture of an icon
class Preview : public MPanelWindow
{
public:
    Preview();
    void show(const std::string &theme, const std::string &icon);

private:
    Checkerboard m_board { this };
    AKImageFrame m_image { &m_board };
};
```

**src/Preview.cpp**

```cpp
#include "Preview.h"
#include "Themes.h"
#include <CZ/AK/AKTheme.h>
#include <CZ/AssetBroker/ABCore.h>
#include <CZ/skia/core/SkCanvas.h>
#include <CZ/skia/core/SkPaint.h>

void Checkerboard::draw(SkCanvas &canvas, const SkSize &size)
{
    const float side { 12.f };
    const bool dark { colorScheme() == CZColorScheme::Dark };

    SkPaint paint;
    paint.setColor(dark ? 0xFF3A3A3A : 0xFFE4E4E4);
    canvas.clear(dark ? 0xFF2A2A2A : 0xFFFFFFFF);
    setOpaque(); // Nothing shows through it: what's behind isn't drawn

    for (int y = 0; y * side < size.height(); y++)
        for (int x = y % 2; x * side < size.width(); x += 2)
            canvas.drawRect(SkRect::MakeXYWH(x * side, y * side, side, side), paint);
}

Preview::Preview()
{
    layout().setWidth(400.f);
    layout().setHeight(400.f);
    setMinSize({ 200, 200 });
    setKeyboardFocusable(true);
    setKeepsKeyboardFocus(true);
    setClosesOnEscape(true);

    m_board.layout().setFlex(1.f);
    m_board.layout().setPadding(YGEdgeAll, 32.f);
    m_image.layout().setFlex(1.f);
}

void Preview::show(const std::string &theme, const std::string &icon)
{
    setPanelTitle(icon);
    m_image.setImageProvider(ABCore::IconProvider(Themes::Key(theme, icon)));

    if (mapped())
        activate();
    else
        setMapped(true);
}
```

## Drawing

CZ::AKCanvas calls `draw()` when its size changes, and keeps the result. Inside it, you draw with
[Skia](https://skia.org), the library that Chrome uses.

- The colors are `0xAARRGGBB`: opacity, red, green and blue.
- `setOpaque()` is an optimization: what's behind isn't drawn, as it can't be seen.

> Before making your own component, look for it in @ref module_kay "Kay": it may already exist.

## The Window

CZ::MPanelWindow is a CZ::MToplevel with a title bar of its own, useful for secondary windows. It's created
once and then shown and hidden, so opening it is instant. `setClosesOnEscape()` needs the keyboard, so the
window has to be focusable.

Add `Preview m_preview;` to `Window`, before `m_commands`, and a command for it:

**src/Window.cpp**

```cpp
m_commands.add("preview", "Preview", "Space", [this]{ m_preview.show(m_theme, m_shown[*m_selected]); }, selected);

// "-" is a divider
m_commands.setMenuBar({
    { "File", { "preview", "-", "close" } },
    { "Edit", { "copy", "-", "find" } },
    { "View", { "small", "medium", "large" } } });

m_commands.fill(menu, { "preview", "-", "copy" });
```

## Double Click

CZ::CZDoubleClick tells whether a press is the second of a double click. In `IconCell`:

**src/IconCell.h**

```cpp
CZSignal<> onDoubleClicked;

CZDoubleClick m_doubleClick;
```

At the end of `pointerButtonEvent()`:

**src/IconCell.cpp**

```cpp
if (event.pressed && m_doubleClick.press())
    onDoubleClicked.notify();
```

And in `makeCell`:

**src/Window.cpp**

```cpp
cell->onDoubleClicked.subscribe(this, [this]{ m_commands.run("preview"); });
```

These are the new `#include` lines of the files that already existed:

```cpp
// src/IconCell.h
#include <CZ/Core/CZDoubleClick.h>

// src/Window.h
#include "Preview.h"
```

Add `'src/Preview.cpp'` to **meson.build**, and open an icon with a double click or with **Space**.

![The preview of an icon](https://i.imgur.com/W3wXrSb.png)

Next: @ref marco_tutorial_11_page
