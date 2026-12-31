#include <CZ/Marco/Private/MHelpTagPrivate.h>
#include <CZ/Marco/Private/MLayerSurfacePrivate.h>
#include <CZ/Core/Events/CZKeyboardEnterEvent.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Marco/Roles/MLayerSurface.h>
#include <CZ/Marco/Roles/MEmojiPopover.h>
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Protocols/Wayland/MWlKeyboard.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/CZCore.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <linux/input-event-codes.h>
#include <unistd.h>
#include <vector>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Core/CZTimer.h>

using namespace CZ;

static const std::unordered_set<MPopup*> *ChildPopups(MSurface &surface) noexcept
{
    switch (surface.role())
    {
    case MSurface::Role::Toplevel:
        return &static_cast<MToplevel&>(surface).childPopups();
    case MSurface::Role::LayerSurface:
        return &static_cast<MLayerSurface&>(surface).imp()->childPopups;
    case MSurface::Role::Popup:
        return &static_cast<MPopup&>(surface).childPopups();
    default:
        return nullptr;
    }
}

/// The menu open over the surface with the keyboard (or with it itself), the one its submenus come from.
static MMenu *OpenMenu(MSurface *focus) noexcept
{
    if (!focus)
        return nullptr;

    if (MMenu *menu { dynamic_cast<MMenu*>(focus) })
    {
        while (MMenu *parent { dynamic_cast<MMenu*>(menu->parent()) })
            menu = parent;

        return menu;
    }

    if (const auto *popups { ChildPopups(*focus) })
        for (MPopup *popup : *popups)
            if (MMenu *menu { dynamic_cast<MMenu*>(popup) }; menu && menu->mapped())
                return menu;

    return nullptr;
}

static bool IsModifier(UInt32 code) noexcept
{
    switch (code)
    {
    case KEY_LEFTCTRL: case KEY_RIGHTCTRL: case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT:
    case KEY_LEFTALT: case KEY_RIGHTALT: case KEY_LEFTMETA: case KEY_RIGHTMETA: case KEY_CAPSLOCK:
        return true;
    default:
        return false;
    }
}

/// Compositors may leave the keyboard in the window a menu was opened from: its keys are the menu's.
static bool TakenByMenu(const CZKeyboardKeyEvent &e) noexcept
{
    auto scene { AKApp::Get()->keyboard().focus() };
    MSurface *focus { scene ? scene->window() : nullptr };
    MMenu *menu { e.isPressed ? OpenMenu(focus) : nullptr };

    if (!menu)
        return false;

    // It gets it as any other key
    if (menu == focus)
        return false;

    // What's typed doesn't reach the window below (e.g. a shortcut opening another one)
    if (IsModifier(e.code))
        return false;

    menu->typed(e);
    return true;
}

/// The window keeps the keyboard while the emojis are shown over it: what's typed is for them.
static bool TakenByEmojis(const CZKeyboardKeyEvent &e) noexcept
{
    return !IsModifier(e.code) && MEmojiPopover::TakeKey(e);
}

bool MWlKeyboard::KeysTaken() noexcept
{
    auto scene { AKApp::Get()->keyboard().focus() };
    MSurface *focus { scene ? scene->window() : nullptr };
    return OpenMenu(focus) || MEmojiPopover::TakesKeys();
}

void MWlKeyboard::keymap(void *data, wl_keyboard *keyboard, UInt32 format, Int32 fd, UInt32 size)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)

    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1)
    {
        MLog(CZError, CZLN, "Unsupported keymap format. Falling back to the default keymap");
        close(fd);
        return;
    }

    auto keymap { CZKeymap::MakeClient(fd, size) };
    close(fd);

    if (!keymap)
    {
        MLog(CZError, CZLN, "Failed to import keymap");
        return;
    }

    MLog(CZTrace, CZLN, "Got a valid keymap from the compositor");
    CZCore::Get()->setKeymap(keymap);
}

void MWlKeyboard::enter(void *data, wl_keyboard *keyboard, UInt32 serial, wl_surface *surface, wl_array *keys)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)

    MLog(CZTrace, "Enter");

    // Destroyed while the event was on its way
    if (!surface)
        return;

    MSurface *surf { static_cast<MSurface*>(wl_surface_get_user_data(surface)) };
    auto kay { AKApp::Get() };
    CZSafeEventQueue queue;
    auto enter { std::make_shared<CZKeyboardEnterEvent>() };
    enter->serial = serial;
    queue.addEvent(enter, surf->scene());

    // Held since before: they aren't presses for this surface (e.g. the Ctrl+W that closed another)
    auto keymap { CZCore::Get()->keymap() };
    UInt32 *keyCodes { static_cast<UInt32*>(keys->data) };
    for (size_t i = 0; i < keys->size/sizeof(UInt32); i++)
    {
        CZKeyboardKeyEvent key {};
        key.serial = serial;
        key.code = keyCodes[i];
        key.isPressed = true;

        if (!keymap->pressedKeys().contains(key.code))
            keymap->feed(key);
    }

    queue.dispatch();
}

void MWlKeyboard::leave(void *data, wl_keyboard *keyboard, UInt32 serial, wl_surface *surface)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)
    CZ_UNUSED(surface)
    CZKeyboardLeaveEvent e {};
    e.serial = serial;
    CZCore::Get()->sendEvent(e, *AKApp::Get());

    // Released elsewhere: unknown from here (the next enter event tells which ones are still held)
    auto keymap { CZCore::Get()->keymap() };
    for (UInt32 code : std::vector<UInt32>(keymap->pressedKeys().begin(), keymap->pressedKeys().end()))
    {
        CZKeyboardKeyEvent key {};
        key.serial = serial;
        key.code = code;
        keymap->feed(key);
    }

    // So are the modifiers (Caps Lock and the layout stay)
    const CZKeyModifiers mods { keymap->modifiers() };
    keymap->updateModifiers(0, 0, mods.locked, mods.group);
}

void MWlKeyboard::key(void *data, wl_keyboard *keyboard, UInt32 serial, UInt32 time, UInt32 key, UInt32 state)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)
    CZ_UNUSED(time);

    auto keymap { CZCore::Get()->keymap() };
    CZKeyboardKeyEvent e {};
    e.serial = serial;
    e.code = key;
    e.isPressed = state == WL_KEYBOARD_KEY_STATE_PRESSED;
    keymap->feed(e);

    // Ctrl+Q in a window quits the app, as it asks to (see MApp::quit(): e.g. to save first). The
    // compositor leaves it to the app. Not in panels (the desktop's bar, dock, etc.)
    const AKScene *focus { AKApp::Get()->keyboard().focus() };

    if (e.isPressed && keymap->ctrl() && !keymap->shift() && !keymap->alt() && !keymap->super() &&
        keymap->baseKeysym(e.code) == XKB_KEY_q && focus && dynamic_cast<MToplevel*>(focus->window()))
    {
        CZTimer::OneShot(0, [](CZTimer*){
            if (auto app { MApp::Get() })
                app->quit();
        });
        return;
    }

    if (!TakenByMenu(e) && !TakenByEmojis(e))
        CZCore::Get()->sendEvent(e, *AKApp::Get());

    if (e.isPressed)
        MHelpTagInput::Pressed();
}

void MWlKeyboard::modifiers(void *data, wl_keyboard *keyboard, UInt32 serial, UInt32 depressed, UInt32 latched, UInt32 locked, UInt32 group)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)
    CZKeyboardModifiersEvent e {};
    e.serial = serial;
    e.modifiers.depressed = depressed;
    e.modifiers.latched = latched;
    e.modifiers.locked = locked;
    e.modifiers.group = group;
    CZCore::Get()->sendEvent(e, *AKApp::Get());
}

void MWlKeyboard::repeat_info(void *data, wl_keyboard *keyboard, Int32 rate, Int32 delay)
{
    CZ_UNUSED(data)
    CZ_UNUSED(keyboard)
    CZCore::Get()->keymap()->setRepeatInfo(delay, rate);
}
