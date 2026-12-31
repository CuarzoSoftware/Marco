# 9. Menus and Shortcuts {#marco_tutorial_09_page}

"Copy" can be in the menu bar, in a context menu, and have a shortcut. With CZ::MCommands you describe it
**once**, and use it in all of them. In `Window`, add these members,
with `m_commands` as the last one of the class:

**src/Window.h**

```cpp
MCommands m_commands { this };

void addCommands();
void setIconSize(float size);

float m_iconSize { 48.f };
```

## Describing Them

**src/Window.cpp**

```cpp
void Window::addCommands()
{
    const auto selected = [this]{ return m_selected.has_value(); };

    // The id, title, shortcut, what it does, and when it's enabled and checked
    m_commands.add("copy", "Copy Name", "⌃C", [this]{
        AKApp::Get()->clipboard()->setText(m_shown[*m_selected], AKApp::Get()->latestInput());
    }, selected);
    m_commands.add("find", "Find", "⌃F", [this]{ m_search.editor.setKeyboardFocus(true); });
    m_commands.add("close", "Close", "⌃W", [this]{ setMapped(false); });
    m_commands.add("small", "Small Icons", "⌃1", [this]{ setIconSize(32.f); }, {}, [this]{ return m_iconSize == 32.f; });
    m_commands.add("medium", "Medium Icons", "⌃2", [this]{ setIconSize(48.f); }, {}, [this]{ return m_iconSize == 48.f; });
    m_commands.add("large", "Large Icons", "⌃3", [this]{ setIconSize(96.f); }, {}, [this]{ return m_iconSize == 96.f; });

    // "-" is a divider
    m_commands.setMenuBar({
        { "File", { "close" } },
        { "Edit", { "copy", "-", "find" } },
        { "View", { "small", "medium", "large" } } });
}
```

`⌃` is Ctrl, `⇧` is Shift, `⌥` is Alt and `⌘` is Super. The last two functions are optional: when the first one returns
false the command is disabled, and the second one shows a check mark.

Call `addCommands()` in the constructor. This is all that the **menu bar** needs: the menus appear in it when
the window is active, thanks to @ref module_heaven "Heaven". In a desktop without a menu bar nothing is
shown, but the shortcuts and the context menu still work.

## Shortcuts

The window gives the commands the keys it doesn't use:

**src/Window.cpp**

```cpp
void Window::keyboardKeyEvent(const CZKeyboardKeyEvent &event)
{
    MToplevel::keyboardKeyEvent(event);

    // The arrows also move the cursor of the search field
    if (!event.isPressed || m_search.editor.hasKeyboardFocus() || m_shown.empty())
    {
        m_commands.handleKey(event);
        return;
    }

    const int columns = m_grid.columns();
    const int last = m_shown.size() - 1;
    int index = m_selected.value_or(0);

    switch (event.code)
    {
    case KEY_LEFT:  index -= 1; break;
    case KEY_RIGHT: index += 1; break;
    case KEY_UP:    index -= columns; break;
    case KEY_DOWN:  index += columns; break;
    default: m_commands.handleKey(event); return;
    }

    if (index >= 0 && index <= last)
        select(index);
}
```

And when the selection changes, the menus are updated. Add this at the end of `select()`:

**src/Window.cpp**

```cpp
m_commands.update(); // Copy Name is enabled or disabled
```

## Context Menu

It's filled with the ids of the commands to show:

**src/Window.cpp**

```cpp
cell->onPressed.subscribe(this, [this](size_t index, const CZPointerButtonEvent &event){
    select(index);

    if (event.button == BTN_RIGHT)
        showMenu(event, [this](MMenu &menu){
            m_commands.fill(menu, { "copy" });
        });
});
cell->onDragged.subscribe(this, [this](size_t index, const CZInputEvent &press){ startDrag(index, press); });
return cell;
```

## Icon Sizes

The View menu changes the size of the icons. The cell receives it as a parameter of `show()`, and
sets it there instead of in its constructor (delete those two lines):

**src/IconCell.h**

```cpp
void show(const std::string &theme, const std::string &icon, size_t index, bool selected, float size);
```

**src/IconCell.cpp**

```cpp
void IconCell::show(const std::string &theme, const std::string &icon, size_t index, bool selected, float size)
{
    m_index = index;
    m_highlight.setBackgroundColor(selected ? AKTheme::UnemphasizedSelectedContentBackground : CZAdaptiveColor(SK_ColorTRANSPARENT));
    m_image.layout().setWidth(size);
    m_image.layout().setHeight(size);
    m_name.setText(icon);
    m_image.setAsyncImageProvider(ABCore::AsyncIconProvider(Themes::Key(theme, icon)));
}
```

**src/Window.cpp**

```cpp
m_grid.bindCell = [this](AKNode &cell, size_t index){
    static_cast<IconCell&>(cell).show(m_theme, m_shown[index], index, index == m_selected, m_iconSize);
};

void Window::setIconSize(float size)
{
    m_iconSize = size;
    m_grid.setCellSize({ size + 52.f, size + 52.f });
    m_grid.reloadItems();

    if (m_selected)
        m_grid.scrollToItem(*m_selected);
}
```

## About

The first menu, the one with the name of the app, is made by the desktop. It already has Hide and Quit, and
its About item is enabled when there's something to show. In `main()`, after `setAppId()`:

**src/main.cpp**

```cpp
// What the About item of the menu bar shows
app->setAbout({
    .name = "Icon Browser",
    .version = "1.0",
    .description = "Shows the icons of the installed themes.",
    .icon = "preferences-desktop-theme" });
```

These are the new `#include` lines of the files that already existed:

```cpp
// src/Window.cpp
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKClipboard.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>

// src/Window.h
#include <CZ/Marco/MCommands.h>
```

![The View menu](https://i.imgur.com/LXdjR7g.png)

Next: @ref marco_tutorial_10_page
