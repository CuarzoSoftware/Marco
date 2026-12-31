#include <CZ/Marco/Protocols/InputMethod/MInputMethodPrivate.h>
#include <CZ/Marco/Protocols/Wayland/MWlKeyboard.h>
#include <CZ/Marco/Roles/MInputPopup.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/CZWeak.h>
#include <algorithm>
#include <cstring>
#include <vector>

using namespace CZ;

/* Kept here, not in MApp::wl, so MApp's layout (its ABI) stays the same */
static zwp_input_method_manager_v2 *s_manager {};

bool MInputMethod::Imp::Bind(wl_registry *registry, UInt32 name, const char *interface) noexcept
{
    if (s_manager || strcmp(interface, zwp_input_method_manager_v2_interface.name) != 0)
        return false;

    s_manager = static_cast<zwp_input_method_manager_v2*>(wl_registry_bind(registry, name, &zwp_input_method_manager_v2_interface, 1));
    return true;
}

static MInputMethod::Imp &Get(void *data) noexcept
{
    return *static_cast<MInputMethod::Imp*>(data);
}

const zwp_input_method_v2_listener MInputMethod::Imp::Listener {
    .activate = [](void *data, zwp_input_method_v2 *){ Get(data).pendingActive = true; Get(data).pendingText = false; },
    .deactivate = [](void *data, zwp_input_method_v2 *){ Get(data).pendingActive = false; },
    .surrounding_text = [](void *data, zwp_input_method_v2 *, const char *, UInt32, UInt32){ Get(data).pendingText = Get(data).pendingOther = true; },
    .text_change_cause = [](void *data, zwp_input_method_v2 *, UInt32 cause){ Get(data).pendingOther = cause == 1; },
    .content_type = [](void *, zwp_input_method_v2 *, UInt32, UInt32){},
    .done = [](void *data, zwp_input_method_v2 *)
    {
        auto &imp { Get(data) };
        imp.doneCount++;
        const bool textChanged { imp.active && imp.pendingActive && imp.pendingText && imp.pendingOther };
        imp.pendingText = false;

        if (textChanged)
            imp.obj.onTextChanged.notify();
        else
            imp.setActive(imp.pendingActive);
    },
    .unavailable = [](void *data, zwp_input_method_v2 *)
    {
        auto &imp { Get(data) };
        CZWeak<MInputMethod> ref { &imp.obj };
        imp.destroy();
        imp.setActive(false);

        if (ref)
            ref->onUnavailable.notify();
    }
};

const zwp_input_method_keyboard_grab_v2_listener MInputMethod::Imp::GrabListener {
    .keymap = [](void *, zwp_input_method_keyboard_grab_v2 *, UInt32 format, Int32 fd, UInt32 size)
    {
        MWlKeyboard::keymap(nullptr, nullptr, format, fd, size);
    },
    .key = [](void *data, zwp_input_method_keyboard_grab_v2 *, UInt32 serial, UInt32 time, UInt32 key, UInt32 state)
    {
        auto &imp { Get(data) };
        auto keymap { CZCore::Get()->keymap() };

        if (!keymap)
            return;

        CZKeyboardKeyEvent e {};
        e.serial = serial;
        e.ms = time;
        e.code = key;
        e.isPressed = state == WL_KEYBOARD_KEY_STATE_PRESSED;
        keymap->feed(e);

        if (e.isPressed && imp.repeatRate > 0 && xkb_keymap_key_repeats(keymap->keymap(), key + 8))
        {
            imp.held = e;
            imp.repeat.start(UInt32(std::max(1, imp.repeatDelay)));
        }
        else if (!e.isPressed && imp.held.code == key)
            imp.repeat.stop();

        imp.obj.onKey.notify(e);
    },
    .modifiers = [](void *, zwp_input_method_keyboard_grab_v2 *, UInt32, UInt32 depressed, UInt32 latched, UInt32 locked, UInt32 group)
    {
        if (auto keymap { CZCore::Get()->keymap() })
            keymap->updateModifiers(depressed, latched, locked, group);
    },
    .repeat_info = [](void *data, zwp_input_method_keyboard_grab_v2 *, Int32 rate, Int32 delay)
    {
        Get(data).repeatRate = rate;
        Get(data).repeatDelay = delay;
    }
};

MInputMethod::Imp::Imp(MInputMethod &obj) noexcept : obj(obj)
{
    repeat.setCallback([this](CZTimer *timer){
        if (!grab || repeatRate <= 0)
            return;

        timer->start(UInt32(std::max(1, 1000 / repeatRate)));
        held.isRepeat = true;
        this->obj.onKey.notify(held);
    });
}

MInputMethod::Imp::~Imp() noexcept
{
    destroy();
}

void MInputMethod::Imp::make() noexcept
{
    auto app { MApp::Get() };

    if (method || !s_manager || !app || !app->wl.seat)
        return;

    doneCount = 0;
    pendingActive = false;
    method = zwp_input_method_manager_v2_get_input_method(s_manager, app->wl.seat);
    zwp_input_method_v2_add_listener(method, &Listener, this);
}

void MInputMethod::Imp::destroy() noexcept
{
    // The compositor destroys them along with it
    for (MInputPopup *popup : std::vector<MInputPopup*>(popups.begin(), popups.end()))
        popup->unsetRole();

    release();

    if (method)
        zwp_input_method_v2_destroy(method);

    method = nullptr;
}

void MInputMethod::Imp::release() noexcept
{
    repeat.stop();

    if (!grab)
        return;

    zwp_input_method_keyboard_grab_v2_release(grab);
    grab = nullptr;

    // Released elsewhere: unknown from here
    if (auto keymap { CZCore::Get()->keymap() })
    {
        for (UInt32 code : std::vector<UInt32>(keymap->pressedKeys().begin(), keymap->pressedKeys().end()))
        {
            CZKeyboardKeyEvent key {};
            key.code = code;
            keymap->feed(key);
        }

        const CZKeyModifiers mods { keymap->modifiers() };
        keymap->updateModifiers(0, 0, mods.locked, mods.group);
    }
}

void MInputMethod::Imp::setActive(bool value) noexcept
{
    if (active == value)
        return;

    active = value;

    if (!active)
        release();

    obj.onActiveChanged.notify();
}

bool MInputMethod::Supported() noexcept
{
    return s_manager != nullptr;
}

MInputMethod::MInputMethod() noexcept
{
    m_imp = std::make_unique<Imp>(*this);
    imp()->make();
}

MInputMethod::~MInputMethod() noexcept
{
    notifyDestruction();
}

bool MInputMethod::active() const noexcept
{
    return imp()->active;
}

void MInputMethod::commit(const std::string &text) noexcept
{
    if (!active() || !imp()->method)
        return;

    zwp_input_method_v2_commit_string(imp()->method, text.c_str());
    zwp_input_method_v2_commit(imp()->method, imp()->doneCount);
}

void MInputMethod::grabKeyboard() noexcept
{
    if (!active() || !imp()->method || imp()->grab)
        return;

    imp()->grab = zwp_input_method_v2_grab_keyboard(imp()->method);
    zwp_input_method_keyboard_grab_v2_add_listener(imp()->grab, &Imp::GrabListener, imp());
}

void MInputMethod::releaseKeyboard() noexcept
{
    imp()->release();
}

void MInputMethod::finish() noexcept
{
    if (!active())
        return;

    imp()->destroy();
    imp()->make();
    imp()->setActive(false);
}
