#include <CZ/Marco/MCommands.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Marco/Nodes/MMenuAction.h>
#include <CZ/Heaven/Client/HNClient.h>
#include <CZ/Heaven/Client/HNTopbar.h>
#include <CZ/Heaven/Client/HNMenu.h>
#include <CZ/Heaven/Client/HNAction.h>
#include <CZ/Heaven/Client/HNToggle.h>
#include <CZ/Heaven/Client/HNDivider.h>
#include <CZ/AK/Nodes/AKCoreTextEditor.h>
#include <CZ/AK/AKScene.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Core/Events/CZWindowStateEvent.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/Utils/CZStringUtils.h>
#include <xkbcommon/xkbcommon.h>
#include <linux/input-event-codes.h>
#include <algorithm>
#include <cstdlib>

using namespace CZ;
using namespace CZ::HNClientAPI;

// A list ("@name") in the menu bar
struct MCommands::MenuList
{
    std::string name;
    HNObject *parent;
    HNMenu *submenu { nullptr }; // Its parent, if it's a submenu...
    HNObject *menu { nullptr };  // ...of this one
    std::vector<std::shared_ptr<HNObject>> items;
};

// The last one shown (see MCommands::Active()), and the app's own name while it shows another's (see setApp())
static CZWeak<MCommands> s_active;
static std::optional<std::string> s_ownName;

MCommands::MCommands(MToplevel *window) noexcept : m_window(window)
{
    if (!m_window)
        return;

    // Its menu bar is the bar's while it's the active window
    m_window->onStatesChanged.subscribe(this, [this](const CZWindowStateEvent &){
        if (m_window->states().has(CZWinActivated))
            activate();
    });
}

MCommands::~MCommands() noexcept
{
    // The bar forgets them as they're destroyed
    m_menuLists.clear();
    m_menuTitles.clear();
    m_toggles.clear();
    m_actions.clear();
    m_objects.clear();
    m_topbar.reset();
}

MCommands::Command &MCommands::add(const std::string &id, const std::string &title, const HNShortcut &shortcut, std::function<void()> run,
                                   std::function<bool()> enabled, std::function<bool()> checked) noexcept
{
    if (!m_commands.contains(id))
        m_order.push_back(id);

    Command &c { m_commands[id] };
    c = {};
    c.title = title;
    c.shortcut = shortcut;
    c.run = std::move(run);
    c.enabled = std::move(enabled);
    c.checked = std::move(checked);
    return c;
}

void MCommands::addList(const std::string &name, std::function<std::vector<Item>()> items) noexcept
{
    m_lists[name] = std::move(items);
}

MCommands::Command *MCommands::find(const std::string &id) noexcept
{
    const auto it { m_commands.find(id) };
    return it == m_commands.end() ? nullptr : &it->second;
}

bool MCommands::enabled(const std::string &id) const noexcept
{
    const auto it { m_commands.find(id) };
    return it != m_commands.end() && (!it->second.enabled || it->second.enabled());
}

bool MCommands::checked(const std::string &id) const noexcept
{
    const auto it { m_commands.find(id) };
    return it != m_commands.end() && it->second.checked && it->second.checked();
}

std::string MCommands::title(const std::string &id) const noexcept
{
    const auto it { m_commands.find(id) };

    if (it == m_commands.end())
        return {};

    return it->second.dynamicTitle ? it->second.dynamicTitle() : it->second.title;
}

bool MCommands::run(const std::string &id) noexcept
{
    if (!enabled(id))
        return false;

    // Copied: the command may replace or remove itself
    const std::string name { id };
    const auto fn { m_commands[id].run };
    const CZWeak<MCommands> self { this };
    onAboutToRun.notify(name);

    if (fn)
        fn();

    if (!self) // E.g. it closed the window
        return true;

    onRun.notify(name);
    update();
    return true;
}

std::string MCommands::match(const CZKeyboardKeyEvent &e) const noexcept
{
    auto keymap { CZCore::Get()->keymap() };

    if (!e.isPressed || !keymap)
        return {};

    UInt32 mods { 0 };
    if (keymap->ctrl())  mods |= HNShortcut::Ctrl;
    if (keymap->shift()) mods |= HNShortcut::Shift;
    if (keymap->alt())   mods |= HNShortcut::Alt;
    if (keymap->super()) mods |= HNShortcut::Super;

    // The key unshifted ("⌃⇧Z"), and as typed, for shortcuts named by a shifted symbol ("⌃+")
    UInt32 base { keymap->baseKeysym(e.code) };
    const UInt32 typed { xkb_keysym_to_lower(xkb_state_key_get_one_sym(keymap->state(), e.code + 8)) };

    switch (e.code)
    {
    case KEY_KPPLUS:  base = XKB_KEY_plus; break;
    case KEY_KPMINUS: base = XKB_KEY_minus; break;
    case KEY_KPENTER: base = XKB_KEY_Return; break;
    default:
        if (e.code >= KEY_KP7 && e.code <= KEY_KPDOT && typed >= XKB_KEY_KP_0 && typed <= XKB_KEY_KP_9)
            base = XKB_KEY_0 + (typed - XKB_KEY_KP_0); // With Num Lock
    }

    // A text field keeps the keys it handles itself
    if (m_window)
        if (dynamic_cast<AKCoreTextEditor*>(m_window->scene().keyboardFocus()))
        {
            const bool command { (mods & (HNShortcut::Ctrl | HNShortcut::Alt | HNShortcut::Super)) != 0 };
            const bool editing { base == XKB_KEY_a || base == XKB_KEY_c || base == XKB_KEY_x || base == XKB_KEY_v || base == XKB_KEY_z };

            if (!command || e.code == KEY_BACKSPACE || e.code == KEY_DELETE ||
                (mods == HNShortcut::Ctrl && editing) || (mods == (HNShortcut::Ctrl | HNShortcut::Shift) && base == XKB_KEY_z))
                return {};
        }

    const auto matches { [&](const HNShortcut &s, UInt32 key){
        if (s.empty())
            return false;

        if (s.key == key && s.modifiers == mods)
            return true;

        // "+" is the key of "=", with Shift or not
        if (s.key == XKB_KEY_plus && key == XKB_KEY_equal && s.modifiers == (mods & ~UInt32(HNShortcut::Shift)))
            return true;

        return s.key == typed && typed != base && s.modifiers == (mods & ~UInt32(HNShortcut::Shift));
    } };

    for (const std::string &id : m_order)
        if (matches(m_commands.at(id).shortcut, base))
            return id;

    // Delete as ⌫
    if (e.code == KEY_DELETE)
        for (const std::string &id : m_order)
            if (matches(m_commands.at(id).shortcut, XKB_KEY_BackSpace))
                return id;

    // Symbols of other layouts' AltGr or Shift, with the key where a US keyboard has them
    UInt32 usual { 0 };

    if (e.code == KEY_LEFTBRACE)
        usual = XKB_KEY_bracketleft;
    else if (e.code == KEY_RIGHTBRACE)
        usual = XKB_KEY_bracketright;
    else if (e.code >= KEY_1 && e.code <= KEY_9)
        usual = XKB_KEY_1 + (e.code - KEY_1);
    else if (e.code == KEY_0)
        usual = XKB_KEY_0;

    if (usual != 0 && usual != base)
        for (const std::string &id : m_order)
            if (const HNShortcut &s { m_commands.at(id).shortcut }; s.key == usual && s.modifiers == mods)
                return id;

    return {};
}

bool MCommands::handleKey(const CZKeyboardKeyEvent &e) noexcept
{
    const std::string id { match(e) };
    return !id.empty() && run(id);
}

void MCommands::fillList(MenuList &list) noexcept
{
    list.items.clear();
    const auto it { m_lists.find(list.name) };

    if (it == m_lists.end())
        return;

    for (Item &item : it->second())
    {
        std::shared_ptr<HNObject> object;

        if (item.title.empty())
            object = HNDivider::Make("", list.parent);
        else if (item.checked)
            object = HNToggle::Make(item.title, item.icon, {}, *item.checked, item.enabled, list.parent);
        else
            object = HNAction::Make(item.title, item.icon, {}, item.enabled, list.parent);

        if (!object)
            continue;

        if (item.run)
            object->onClicked.subscribe(this, [run = std::move(item.run)](HNObject*){ run(); });

        list.items.emplace_back(std::move(object));
    }

    if (list.submenu)
        list.submenu->setEnabled(!list.items.empty());
}

void MCommands::setMenuBar(const std::vector<Menu> &menus) noexcept
{
    m_menus = menus;
    build();
}

void MCommands::build() noexcept
{
    m_menuLists.clear();
    m_menuTitles.clear();
    m_toggles.clear();
    m_actions.clear();
    m_objects.clear();
    m_topbar.reset();

    auto heaven { MApp::Get() ? MApp::Get()->heaven() : nullptr };

    if (!heaven || m_menus.empty())
        return;

    m_topbar = HNTopbar::Make();

    if (!m_topbar)
        return;

    for (const Menu &m : m_menus)
    {
        auto menu { HNMenu::Make(m.dynamicTitle ? m.dynamicTitle() : m.title, "", true, m_topbar.get()) };

        if (!menu)
            continue;

        if (m.dynamicTitle)
            m_menuTitles.emplace_back(m.dynamicTitle, menu);

        m_objects.emplace_back(menu);
        menu->onAboutToShow.subscribe(this, [this](HNMenu *menu){ aboutToShow(menu); });
        HNObject *parent { menu.get() };
        HNMenu *submenu { nullptr };

        for (size_t i = 0; i < m.items.size(); i++)
        {
            const std::string &id { m.items[i] };

            if (id.starts_with('>'))
            {
                if (auto sub { HNMenu::Make(id.substr(1), "", true, menu.get()) })
                {
                    m_objects.emplace_back(sub);
                    sub->onAboutToShow.subscribe(this, [this](HNMenu *menu){ aboutToShow(menu); });
                    parent = submenu = sub.get();
                }
                continue;
            }

            if (id == "<")
            {
                parent = menu.get();
                continue;
            }

            if (id == "-")
            {
                m_objects.emplace_back(HNDivider::Make("", parent));
                continue;
            }

            if (id.starts_with('@'))
            {
                auto &list { m_menuLists.emplace_back(std::make_unique<MenuList>()) };
                list->name = id.substr(1);
                list->parent = parent;

                // The only thing in a submenu: disabled while it's empty
                if (submenu && parent == submenu && m.items[i - 1].starts_with('>') && (i + 1 == m.items.size() || m.items[i + 1] == "<"))
                {
                    list->submenu = submenu;
                    list->menu = menu.get();
                }

                fillList(*list);
                continue;
            }

            const Command *c { find(id) };

            if (!c)
                continue;

            if (c->checked)
            {
                if (auto toggle { HNToggle::Make(title(id), "", c->shortcut, c->checked(), enabled(id), parent) })
                {
                    if (c->radio)
                        toggle->setStyle(HNToggle::Style::Radio);

                    toggle->onClicked.subscribe(this, [this, id](HNObject*){ run(id); });
                    m_toggles.emplace_back(id, toggle);
                }
                continue;
            }

            if (auto action { HNAction::Make(title(id), "", c->shortcut, enabled(id), parent) })
            {
                action->onClicked.subscribe(this, [this, id](HNObject*){ run(id); });
                m_actions.emplace_back(id, action);
            }
        }
    }

    if (m_window && m_window->states().has(CZWinActivated))
        activate();
    else
        heaven->commit();
}

void MCommands::aboutToShow(HNObject *menu) noexcept
{
    for (auto &list : m_menuLists)
        if (list->parent == menu || list->menu == menu)
            fillList(*list);

    update();
}

void MCommands::update() noexcept
{
    auto heaven { MApp::Get() ? MApp::Get()->heaven() : nullptr };

    if (!heaven || !m_topbar)
        return;

    for (auto &[id, action] : m_actions)
    {
        action->setEnabled(enabled(id));
        action->setTitle(title(id));
    }

    for (auto &[id, toggle] : m_toggles)
    {
        toggle->setEnabled(enabled(id));
        toggle->setTitle(title(id));
        toggle->setChecked(checked(id));
    }

    for (auto &[title, menu] : m_menuTitles)
        menu->setTitle(title());

    heaven->commit();
}

void MCommands::activate() noexcept
{
    auto heaven { MApp::Get() ? MApp::Get()->heaven() : nullptr };

    if (!heaven || !m_topbar)
        return;

    if (!m_appName.empty())
    {
        if (!s_ownName)
            s_ownName = heaven->name();

        heaven->setName(m_appName);
    }
    else if (s_ownName)
    {
        heaven->setName(*s_ownName);
        s_ownName.reset();
    }

    s_active.reset(this);
    heaven->setActiveTopbar(m_topbar.get());
    update();
}

void MCommands::setApp(const std::string &name, std::function<void()> quit) noexcept
{
    m_appName = name;
    m_quit = std::move(quit);

    if (Active() == this)
        activate();
}

MCommands *MCommands::Active() noexcept
{
    auto heaven { HNClient::Get() };
    MCommands *active { s_active.get() };
    return heaven && active && active->m_topbar && heaven->activeTopbar() == active->m_topbar.get() ? active : nullptr;
}

void MCommands::fill(MMenu &menu, const std::vector<std::string> &items, bool hideDisabled) noexcept
{
    MMenu *target { &menu };
    bool divider { false }; // One is pending: added before the next item

    for (const std::string &id : items)
    {
        if (id.starts_with('>'))
        {
            target = &menu.addMenu(id.substr(1));
            divider = false;
            continue;
        }

        if (id == "<")
        {
            target = &menu;
            continue;
        }

        if (id == "-")
        {
            divider = true;
            continue;
        }

        if (id.starts_with('@'))
        {
            if (const auto it { m_lists.find(id.substr(1)) }; it != m_lists.end())
                for (Item &item : it->second())
                {
                    if (item.title.empty() || divider)
                        target->addDivider();

                    divider = false;

                    if (item.title.empty())
                        continue;

                    MMenuAction &action { target->addAction(item.title, std::move(item.run), item.enabled) };

                    if (item.checked)
                        action.setChecked(*item.checked);
                }
            continue;
        }

        const Command *c { find(id) };

        if (!c || (hideDisabled && !enabled(id)))
            continue;

        if (divider)
        {
            target->addDivider();
            divider = false;
        }

        MMenuAction &action { target->addAction(title(id), [this, id]{ run(id); }, enabled(id)) };
        action.setShortcut(c->shortcut.toSymbols());

        if (c->checked)
            action.setChecked(c->checked());
    }
}

MCommands::Script::Script(const char *variable, std::function<void(const std::string &)> run, UInt32 startMs, UInt32 gapMs) noexcept :
    m_run(std::move(run)),
    m_gapMs(gapMs)
{
    if (const char *list { getenv(variable) })
        m_ids = CZStringUtils::Split(list, ',', true);

    m_timer.setCallback([this](CZTimer *){ next(); });

    if (!m_ids.empty())
        m_timer.start(startMs);
}

void MCommands::Script::next() noexcept
{
    while (m_next < m_ids.size())
    {
        const std::string &id { m_ids[m_next++] };
        UInt32 delay { m_gapMs };

        if (id.starts_with("wait:"))
            delay = std::max(1, std::atoi(id.c_str() + 5));
        else
            m_run(id);

        if (delay > 0)
        {
            if (m_next < m_ids.size())
                m_timer.start(delay);

            return;
        }
    }
}
