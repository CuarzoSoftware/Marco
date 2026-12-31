# 7. Mouse and Keyboard {#marco_tutorial_07_page}

## Clicks

The mouse sends its events to the node below it, which receives them in its virtual methods. `IconCell`
overrides `pointerButtonEvent()` and tells the window with its own **signal**. That way the cell doesn't
need to know anything about the window:

**src/IconCell.h**

```cpp
#pragma once

#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/Core/CZSignal.h>

using namespace CZ;

// An icon of the grid, with its name below
class IconCell : public AKContainer
{
public:
    IconCell();
    void show(const std::string &theme, const std::string &icon, size_t index, bool selected);

    CZSignal<size_t, const CZPointerButtonEvent&> onPressed;

protected:
    void pointerButtonEvent(const CZPointerButtonEvent &event) override;

private:
    size_t m_index { 0 };
    AKRoundSolidColor m_highlight;
    AKImageFrame m_image { this };
    AKText m_name { "", this };
};
```

**src/IconCell.cpp**

```cpp
void IconCell::pointerButtonEvent(const CZPointerButtonEvent &event)
{
    AKContainer::pointerButtonEvent(event);

    if (event.pressed)
        onPressed.notify(m_index, event);
}
```

The cell also gets `m_highlight`, a rounded rectangle behind the icon. It's **absolute**: it's placed over
its parent without taking space from the other children. Now the constructor needs to create it, and
`show()` changes its color:

**src/IconCell.cpp**

```cpp
IconCell::IconCell() :
    m_highlight(SK_ColorTRANSPARENT, CZBorderRadius::Make(8), this)
{
    layout().setAlignItems(YGAlignCenter);
    layout().setJustifyContent(YGJustifyCenter);
    layout().setGap(YGGutterAll, 8.f);
    layout().setPadding(YGEdgeHorizontal, 4.f);

    // Behind the rest, as big as the cell
    m_highlight.layout().setPositionType(YGPositionTypeAbsolute);
    m_highlight.layout().setWidthPercent(100.f);
    m_highlight.layout().setHeightPercent(100.f);
    m_highlight.layout().setPosition(YGEdgeLeft, 0.f);
    m_highlight.layout().setPosition(YGEdgeTop, 0.f);

    m_image.layout().setWidth(48.f);
    m_image.layout().setHeight(48.f);
    m_name.setFontSize(11.f);
    m_name.setTruncates(true);
    m_name.layout().setMaxWidthPercent(100.f);
}

void IconCell::show(const std::string &theme, const std::string &icon, size_t index, bool selected)
{
    m_index = index;
    m_highlight.setBackgroundColor(selected ? AKTheme::UnemphasizedSelectedContentBackground : CZAdaptiveColor(SK_ColorTRANSPARENT));
    m_name.setText(icon);
    m_image.setAsyncImageProvider(ABCore::AsyncIconProvider(Themes::Key(theme, icon)));
}
```

## Selecting

`Window` remembers which icon is selected, if any:

**src/Window.h**

```cpp
protected:
    void keyboardKeyEvent(const CZKeyboardKeyEvent &event) override;

void select(std::optional<size_t> index);

std::optional<size_t> m_selected; // Of m_shown
```

Each new cell is subscribed to, and `bindCell` also tells it whether it's the selected one:

**src/Window.cpp**

```cpp
m_grid.makeCell = [this]{
    auto cell { std::make_unique<IconCell>() };
    cell->onPressed.subscribe(this, [this](size_t index, const CZPointerButtonEvent &){ select(index); });
    return cell;
};

m_grid.bindCell = [this](AKNode &cell, size_t index){
    static_cast<IconCell&>(cell).show(m_theme, m_shown[index], index, index == m_selected);
};
```

Changing the selection means filling two cells again: the old one and the new one.

**src/Window.cpp**

```cpp
void Window::select(std::optional<size_t> index)
{
    const std::optional<size_t> previous { m_selected };
    m_selected = index;

    // Both cells changed
    if (previous && *previous < m_shown.size())
        m_grid.reloadItem(*previous);

    if (index)
    {
        m_grid.reloadItem(*index);
        m_grid.scrollToItem(*index);
        m_subtitle.setText(m_shown[*index]);
    }
    else
        m_subtitle.setText(std::to_string(m_shown.size()) + " icons");
}
```

`filter()` now ends with `select({})`, as the indexes are different after each search:

**src/Window.cpp**

```cpp
void Window::filter()
{
    const std::string query { Lowercase(m_search.text()) };
    m_shown.clear();

    for (const std::string &icon : m_icons)
        if (Lowercase(icon).find(query) != std::string::npos)
            m_shown.push_back(icon);

    m_grid.setItemCount(m_shown.size());
    m_grid.setOffsetY(0.f); // Back to the top
    select({});
}
```

## Keys

Keys go to the node with the **keyboard focus**, and are also received by the window. In the constructor, the
window is allowed to have the focus, and it keeps it when the user clicks something that doesn't use the
keyboard:

**src/Window.cpp**

```cpp
// The window gets the keys, unless the search field is being used
setKeyboardFocusable(true);
setKeepsKeyboardFocus(true);

// By default the arrows scroll: here they move the selection
m_grid.setKeyboardScrolling(false);
m_list.setKeyboardScrolling(false);

void Window::keyboardKeyEvent(const CZKeyboardKeyEvent &event)
{
    MToplevel::keyboardKeyEvent(event);

    // The arrows also move the cursor of the search field
    if (!event.isPressed || m_search.editor.hasKeyboardFocus() || m_shown.empty())
        return;

    const int columns = m_grid.columns();
    const int last = m_shown.size() - 1;
    int index = m_selected.value_or(0);

    switch (event.code)
    {
    case KEY_LEFT:  index -= 1; break;
    case KEY_RIGHT: index += 1; break;
    case KEY_UP:    index -= columns; break;
    case KEY_DOWN:  index += columns; break;
    default: return;
    }

    if (index >= 0 && index <= last)
        select(index);
}
```

The key codes, like `KEY_LEFT`, are the **position** of a key, not what's printed
on it, which is just what's needed for arrows.

> When you override an event, call the original method too, unless you want to disable what it does.

These are the new `#include` lines of the files that already existed:

```cpp
// src/IconCell.cpp
#include <CZ/Core/Events/CZPointerButtonEvent.h>

// src/Window.cpp
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>

// src/Window.h
#include <optional>
```

![An icon selected with the arrow keys](https://i.imgur.com/6s1YuSQ.png)

Next: @ref marco_tutorial_08_page
