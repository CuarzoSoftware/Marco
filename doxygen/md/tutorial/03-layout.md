# 3. Sidebar and Content {#marco_tutorial_03_page}

The window will have a lot in it, so it gets its own class. Its nodes are members: they're created and
destroyed with it.

**src/Window.h**

```cpp
#pragma once

#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Nodes/MSidebar.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Effects/AKEdgeShadow.h>
#include <CZ/AK/AKTheme.h>

using namespace CZ;

class Window : public MToplevel
{
public:
    Window();

private:
    MSidebar m_sidebar { this };

    AKSolidColor m_content { AKTheme::WindowBackground, this };
    AKContainer m_header { YGFlexDirectionRow, false, &m_content };
    AKContainer m_titles { YGFlexDirectionColumn, false, &m_header };
    AKText m_title { "Icon Browser", &m_titles };
    AKText m_subtitle { "Choose a theme", &m_titles };
    AKEdgeShadow m_sidebarShadow { CZEdgeLeft, &m_content };
};
```

Read it as a tree. The last parameter of each node is its parent: the window contains `m_sidebar` and
`m_content`, which contains `m_header`, and so on.

- CZ::MSidebar has the window's buttons (close, minimize and maximize) and blurs what's behind the
  window. Your nodes go into its `content`.
- CZ::AKSolidColor is a rectangle of one color.
- CZ::AKContainer draws nothing: it only groups its children, in a row or in a column.
- CZ::AKEdgeShadow is a thin shadow at one edge of its parent, here between the sidebar and the content.

> Members are created in the order they're written, so a parent must be above its children.

**src/Window.cpp**

```cpp
#include "Window.h"
#include <CZ/Marco/MApp.h>

Window::Window()
{
    setTitle("Icon Browser");
    setColor(CZAdaptiveColor(SK_ColorTRANSPARENT)); // The sidebar shows the blur through it
    layout().setFlexDirection(YGFlexDirectionRow); // [sidebar | content]
    layout().setWidth(900.f);
    layout().setHeight(600.f);
    setMinSize({ 560, 300 });

    // Takes all the width the sidebar leaves free
    m_content.layout().setFlex(1.f);
    m_content.enableChildrenClipping(false); // Its shadow is drawn outside of it, over the sidebar
    m_sidebarShadow.enableDiminishOpacityOnInactive(true);

    // A bar at the top: the window is moved by dragging it
    m_header.userCaps.add(UCWindowMove);
    m_header.layout().setHeight(MSidebar::HeaderHeight);
    m_header.layout().setAlignItems(YGAlignCenter);
    m_header.layout().setPadding(YGEdgeHorizontal, 20.f);
    m_header.layout().setGap(YGGutterAll, 20.f);

    m_titles.setPassive(); // The pointer goes through it, to the header
    m_titles.layout().setFlex(1.f);
    m_title.setFontStyle(SkFontStyle::Bold());
    m_title.setTruncates(true);
    m_subtitle.setFontSize(11.f);
    m_subtitle.setTextColor(AKTheme::SecondaryLabel);

    // Quit when it's closed
    onMappedChanged.subscribe(this, [this]{
        if (!mapped())
            MApp::Get()->exit();
    });
}
```

- Windows have an opaque background. It's made transparent so that the blur is seen through the sidebar. The
  content has its own color, so it stays opaque.
- `setFlex(1.f)` makes the content grow with the window, while the sidebar keeps its width.
- @ref CZ::AKNode::UCWindowMove "UCWindowMove" turns the header into a title bar: dragging it moves the
  window.
- `m_titles` covers a part of the header. As it's passive, the mouse ignores it and reaches the header.

`main()` gets much shorter:

**src/main.cpp**

```cpp
#include "Window.h"
#include <CZ/Marco/MApp.h>

using namespace CZ;

int main()
{
    // Connects to the compositor
    auto app { MApp::Make() };

    if (!app)
        return 1;

    app->setAppId("org.example.IconBrowser");

    Window window;
    window.setMapped(true);

    // Waits for events and handles them, until app->exit() is called
    return app->run();
}
```

Add the new file to **meson.build**:

**meson.build**

```meson
sources: [
    'src/main.cpp',
    'src/Window.cpp',
],
```

![The empty window](https://i.imgur.com/6snMs4X.png)

Now it can be moved, resized, maximized and closed.

Next: @ref marco_tutorial_04_page
