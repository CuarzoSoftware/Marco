# 6. Searching {#marco_tutorial_06_page}

The grid will show a second list, only with the icons that match the search. Add to `Window`:

**src/Window.h**

```cpp
void filter();

std::vector<std::string> m_shown; // Those matching the search
```

And the field, a child of the header. Write it after `m_subtitle`:

**src/Window.h**

```cpp
AKSearchField m_search { "Search", &m_header };
```

The header is a row and the titles take all the free space (`setFlex(1.f)`), so the field ends up at the
right without any more code. In the constructor:

**src/Window.cpp**

```cpp
m_search.layout().setWidth(200.f);
m_search.onTextChanged.subscribe(this, [this](const std::string &){ filter(); });
```

CZ::AKSearchField already has the magnifying glass, the clear button, and everything expected from a text
field: selection, clipboard, undo...

The grid now reads from `m_shown`:

**src/Window.cpp**

```cpp
m_grid.bindCell = [this](AKNode &cell, size_t index){
    static_cast<IconCell&>(cell).show(m_theme, m_shown[index]);
};
```

And `filter()` decides what's in it. It runs when the text changes, and also when the theme does:

**src/Window.cpp**

```cpp
void Window::showTheme(const std::string &id)
{
    m_theme = id;
    m_icons = m_themes.icons(id);
    m_title.setText(m_list.selectedItem()->label.text());
    filter();
}

static std::string Lowercase(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return std::tolower(c); });
    return text;
}

void Window::filter()
{
    const std::string query { Lowercase(m_search.text()) };
    m_shown.clear();

    for (const std::string &icon : m_icons)
        if (Lowercase(icon).find(query) != std::string::npos)
            m_shown.push_back(icon);

    m_subtitle.setText(std::to_string(m_shown.size()) + " icons");
    m_grid.setItemCount(m_shown.size());
    m_grid.setOffsetY(0.f); // Back to the top
}
```

An empty search matches everything, so that case needs no special code.

These are the new `#include` lines of the files that already existed:

```cpp
// src/Window.cpp
#include <algorithm>

// src/Window.h
#include <CZ/AK/Nodes/AKSearchField.h>
```

![Searching for folder](https://i.imgur.com/taWt6xA.png)

Next: @ref marco_tutorial_07_page
