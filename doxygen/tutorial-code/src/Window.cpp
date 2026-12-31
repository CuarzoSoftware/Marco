#include "Window.h"
#include "IconCell.h"
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Marco/MFileChooser.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKClipboard.h>
#include <CZ/AssetBroker/ABCore.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <algorithm>
#include <linux/input-event-codes.h>
#include <unistd.h>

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

    // One row per theme
    m_list.layout().setFlex(1.f);
    m_list.addSection("Icon Themes");

    for (const Themes::Theme &theme : m_themes.list())
        m_list.addItem(theme.name, "palette", AKTheme::SystemBlue, theme.id);

    m_list.onSelectionChanged.subscribe(this, [this](AKSidebarItem *item){
        if (item)
            showTheme(item->id);
    });

    m_search.layout().setWidth(200.f);
    m_search.onTextChanged.subscribe(this, [this](const std::string &){ filter(); });

    // The icons
    m_grid.layout().setFlex(1.f);
    m_grid.setCellSize({ 100.f, 100.f });
    m_grid.setSpacing(4.f, 4.f);
    m_grid.setContentPadding(16.f);

    // Under the header, only while there are icons hidden behind it
    m_headerShadow.setHeaderSize(MSidebar::HeaderHeight);
    m_headerShadow.setStrength(0.6f);
    m_headerShadow.showWhileScrolled(&m_grid);

    m_grid.makeCell = [this]{
        auto cell { std::make_unique<IconCell>() };
        cell->onPressed.subscribe(this, [this](size_t index, const CZPointerButtonEvent &event){
            select(index);

            if (event.button == BTN_RIGHT)
                showMenu(event, [this](MMenu &menu){
                    m_commands.fill(menu, { "preview", "-", "copy" });
                });
        });
        cell->onDoubleClicked.subscribe(this, [this]{ m_commands.run("preview"); });
        cell->onDragged.subscribe(this, [this](size_t index, const CZInputEvent &press){ startDrag(index, press); });
        return cell;
    };
    m_grid.bindCell = [this](AKNode &cell, size_t index){
        static_cast<IconCell&>(cell).show(m_theme, m_shown[index], index, index == m_selected, m_iconSize);
    };

    // The window gets the keys, unless the search field is being used
    setKeyboardFocusable(true);
    setKeepsKeyboardFocus(true);

    // By default the arrows scroll: here they move the selection
    m_grid.setKeyboardScrolling(false);
    m_list.setKeyboardScrolling(false);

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

    addCommands();

    // Quit when it's closed
    onMappedChanged.subscribe(this, [this]{
        if (!mapped())
            MApp::Get()->exit();
    });

    // Start with the first theme
    if (!m_list.items().empty())
        m_list.setSelectedItem(m_list.items().front());
}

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

    m_grid.setItemCount(m_shown.size());
    m_grid.setOffsetY(0.f); // Back to the top
    select({});
}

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

    m_commands.update(); // Copy Name is enabled or disabled
}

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

void Window::addCommands()
{
    const auto selected = [this]{ return m_selected.has_value(); };

    // The id, title, shortcut, what it does, and when it's enabled and checked
    m_commands.add("preview", "Preview", "Space", [this]{ m_preview.show(m_theme, m_shown[*m_selected]); }, selected);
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
        { "File", { "preview", "-", "close" } },
        { "Edit", { "copy", "-", "find" } },
        { "View", { "small", "medium", "large" } } });
}

void Window::setIconSize(float size)
{
    m_iconSize = size;
    m_grid.setCellSize({ size + 52.f, size + 52.f });
    m_grid.reloadItems();

    if (m_selected)
        m_grid.scrollToItem(*m_selected);
}
