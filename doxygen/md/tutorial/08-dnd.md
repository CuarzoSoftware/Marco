# 8. Drag and Drop {#marco_tutorial_08_page}

In a drag there are two apps that don't know each other. It works like this:

1. The first one says which **formats** it can give, and which **actions** it allows (copy, move).
2. The other one accepts it, or not, depending on where the pointer is.
3. After the drop, it asks for the data in the format it prefers.

Files are dragged in the `text/uri-list` format: their addresses, one per line. The desktop and any file manager understand it, and
**they** copy the file.

## Noticing It

A drag starts when the pointer moves a bit with the button held. A few pixels are ignored, because hands
aren't perfectly still during a click. In `IconCell`, add these members:

**src/IconCell.h**

```cpp
CZSignal<size_t, const CZInputEvent&> onDragged; // With the press that started it

void pointerMoveEvent(const CZPointerMoveEvent &event) override;

std::optional<CZPointerButtonEvent> m_press; // While the button is held
SkPoint m_pressPos;
```

**src/IconCell.cpp**

```cpp
void IconCell::pointerButtonEvent(const CZPointerButtonEvent &event)
{
    AKContainer::pointerButtonEvent(event);

    if (event.pressed)
        onPressed.notify(m_index, event);

    if (event.button != BTN_LEFT)
        return;

    m_press.reset();
    grabPointer(event.pressed); // Get its moves until it's released, also outside of the cell

    if (event.pressed)
    {
        m_press = event;
        m_pressPos = AKApp::Get()->pointer().pos();
    }
}

void IconCell::pointerMoveEvent(const CZPointerMoveEvent &event)
{
    AKContainer::pointerMoveEvent(event);

    // Moved a bit with the button held: it's a drag, not a click
    if (!m_press || SkPoint::Distance(event.pos, m_pressPos) < 6.f)
        return;

    const CZPointerButtonEvent press { *m_press };
    m_press.reset();
    grabPointer(false);
    onDragged.notify(m_index, press);
}
```

@ref CZ::AKNode::grabPointer() "grabPointer()" keeps the events coming to this cell even if the pointer leaves
it.

## The File

`Themes` needs to find the file of an icon:

**src/Themes.h**

```cpp
std::filesystem::path file(const std::string &id, const std::string &icon);
```

**src/Themes.cpp**

```cpp
std::filesystem::path Themes::file(const std::string &id, const std::string &icon)
{
    // The largest version there is
    const XDGIcon *found { m_kit->iconThemeManager().findIcon(icon, 512, 1, XDGIcon::PNG | XDGIcon::SVG, { id }) };

    if (!found)
        return {};

    // Many icons are links to others: the real file
    std::error_code error;
    return std::filesystem::canonical(found->getPath(found->extensions() & XDGIcon::SVG ? XDGIcon::SVG : XDGIcon::PNG), error);
}
```

> Themes save space with links: `add-folder.svg` may be a link to `folder-new.svg`. The copy has the name of
> the real file.

## Starting It

CZ::MDND is the drag and also the picture that follows the pointer. It's a surface, so it can have any node
inside. In `Window`:

**src/Window.h**

```cpp
void startDrag(size_t index, const CZInputEvent &press);

// What's being dragged
MDND m_drag;
AKImageFrame m_dragImage { &m_drag };
std::string m_dragUri;
```

In the constructor:

**src/Window.cpp**

```cpp
// The picture that follows the pointer while dragging
m_drag.layout().setWidth(64.f);
m_drag.layout().setHeight(64.f);
m_drag.setHotspot({ 32, 32 });
m_dragImage.layout().setFlex(1.f);

// Whoever gets the drop asks for the data: it's written to a file descriptor
m_drag.onSend = [this](const std::string &, int fd){
    if (write(fd, m_dragUri.data(), m_dragUri.size()) < 0)
        perror("Can't send the icon");
};
```

`onSend` is called when the other app asks for the data. Don't close `fd`: Marco does it.

Subscribe each cell in `makeCell`:

**src/Window.cpp**

```cpp
cell->onDragged.subscribe(this, [this](size_t index, const CZInputEvent &press){ startDrag(index, press); });
```

And start it:

**src/Window.cpp**

```cpp
void Window::startDrag(size_t index, const CZInputEvent &press)
{
    const std::filesystem::path file { m_themes.file(m_theme, m_shown[index]) };

    if (file.empty())
        return;

    // Files are dragged as a list of URIs, one per line
    m_dragUri = MFileChooser::PathToUri(file) + "\r\n";
    m_dragImage.setImageProvider(ABCore::IconProvider(Themes::Key(m_theme, m_shown[index])));
    m_drag.start(*this, press, { "text/uri-list" }, MDND::Action::Copy);
}
```

`start()` needs the event that caused it, because the desktop only allows drags that come from a real click.

These are the new `#include` lines of the files that already existed:

```cpp
// src/IconCell.cpp
#include <CZ/AK/AKApp.h>
#include <CZ/Core/Events/CZPointerMoveEvent.h>
#include <linux/input-event-codes.h>

// src/IconCell.h
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <optional>

// src/Window.cpp
#include <CZ/Marco/MFileChooser.h>
#include <CZ/AssetBroker/ABCore.h>
#include <unistd.h>

// src/Window.h
#include <CZ/Marco/Roles/MDND.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
```

![An icon dragged to the desktop](https://i.imgur.com/IJzEqcv.jpg)

The pointer shows a **+** where the icon can be copied. Drop it on the desktop, in a folder or in an
image editor.

Next: @ref marco_tutorial_09_page
