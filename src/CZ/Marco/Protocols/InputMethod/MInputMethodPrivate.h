#ifndef CZ_MINPUTMETHODPRIVATE_H
#define CZ_MINPUTMETHODPRIVATE_H

#include <CZ/Marco/Extensions/MInputMethod.h>
#include <CZ/Marco/Protocols/InputMethod/input-method-unstable-v2-client.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Core/CZTimer.h>
#include <unordered_set>

struct wl_registry;

class CZ::MInputMethod::Imp
{
public:
    Imp(MInputMethod &obj) noexcept;
    ~Imp() noexcept;

    /// @return Whether it was the manager's global
    static bool Bind(wl_registry *registry, UInt32 name, const char *interface) noexcept;

    void make() noexcept;
    void destroy() noexcept;
    void release() noexcept;
    void setActive(bool active) noexcept;

    static const zwp_input_method_v2_listener Listener;
    static const zwp_input_method_keyboard_grab_v2_listener GrabListener;

    MInputMethod &obj;
    zwp_input_method_v2 *method { nullptr };
    zwp_input_method_keyboard_grab_v2 *grab { nullptr };
    std::unordered_set<MInputPopup*> popups; // With a role
    UInt32 doneCount { 0 };
    bool active { false }, pendingActive { false };
    bool pendingText { false }, pendingOther { false }; // Told since the last done, and changed by something else
    CZKeyboardKeyEvent held;
    CZTimer repeat;
    Int32 repeatRate { 0 }, repeatDelay { 0 };
};

#endif // CZ_MINPUTMETHODPRIVATE_H
