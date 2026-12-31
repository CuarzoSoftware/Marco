#include <CZ/Marco/Protocols/TextInput/MTextInput.h>
#include <CZ/Marco/Protocols/TextInput/text-input-unstable-v3-client.h>
#include <CZ/Marco/Protocols/Wayland/MWlKeyboard.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKTextInputClient.h>
#include <CZ/AK/Nodes/AKNode.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/Core/CZWeak.h>
#include <cstring>

using namespace CZ;

static constexpr size_t MaxText { 3000 }; // Messages are up to 4096 bytes

/* Kept here, not in MApp::wl, so MApp's layout (its ABI) stays the same */
static zwp_text_input_manager_v3 *s_manager {};
static zwp_text_input_v3 *s_textInput {};
static wl_surface *s_surface {}; // The one it's in, told by the compositor

// What the compositor knows
static CZWeak<AKNode> s_node; // An AKTextInputClient
static AKTextInputClient::InputContext s_context;
static SkIRect s_caret {};
static UInt32 s_hints {}, s_purpose {}, s_compositionsEnded {};
static bool s_enabled { false };

static AKTextInputClient::InputEdit s_pending;

static AKTextInputClient *ClientFor(const wl_surface *surface) noexcept
{
    auto app { AKApp::Get() };
    AKScene *scene { app ? app->keyboard().focus() : nullptr };
    const MSurface *window { scene ? scene->window() : nullptr };

    // The keys typed now are for a menu or for the emojis
    if (!surface || !window || window->wlSurface() != surface || MWlKeyboard::KeysTaken())
        return nullptr;

    auto *client { dynamic_cast<AKTextInputClient*>(scene->keyboardFocus()) };
    return client && client->editing() ? client : nullptr;
}

static UInt32 PurposeOf(const AKTextInputClient &client) noexcept
{
    using enum AKTextInputClient::InputPurpose;

    switch (client.inputPurpose())
    {
    case Digits:   return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_DIGITS;
    case Number:   return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NUMBER;
    case Phone:    return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PHONE;
    case URL:      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_URL;
    case Email:    return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_EMAIL;
    case Password: return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PASSWORD;
    case Normal:   break;
    }

    return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NORMAL;
}

static void Disable() noexcept
{
    if (!s_enabled)
        return;

    s_enabled = false;

    // The input method forgets it
    if (auto *client { dynamic_cast<AKTextInputClient*>(s_node.get()) })
        client->endComposition();

    s_node.reset();
    zwp_text_input_v3_disable(s_textInput);
    zwp_text_input_v3_commit(s_textInput);
}

// Whether it's the one the compositor knows
static bool IsCurrent(const AKTextInputClient *client) noexcept
{
    return client && s_node && dynamic_cast<AKTextInputClient*>(s_node.get()) == client && client->compositionsEnded() == s_compositionsEnded;
}

static void SyncState(bool inputMethodCause) noexcept
{
    AKTextInputClient *client { ClientFor(s_surface) };

    // Another field, or the text being composed was left by something else (e.g. a click): it starts again
    if (s_enabled && !IsCurrent(client))
        Disable();

    if (!client)
        return;

    const bool password { client->passwordMode() };
    UInt32 hints { ZWP_TEXT_INPUT_V3_CONTENT_HINT_NONE };

    if (client->multiline())
        hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_MULTILINE;

    if (password)
        hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_HIDDEN_TEXT | ZWP_TEXT_INPUT_V3_CONTENT_HINT_SENSITIVE_DATA;

    const UInt32 purpose { PurposeOf(*client) };

    // A web page is a single client for all its fields: this is another one, so nothing of the previous one is kept
    if (s_enabled && (hints != s_hints || purpose != s_purpose))
        Disable();

    // Passwords aren't told
    const auto context { password ? AKTextInputClient::InputContext {} : client->inputContext(MaxText) };
    const SkIRect caret { client->caretWorldRect().roundOut() };
    const bool enable { !s_enabled };

    if (enable)
    {
        s_enabled = true;
        s_node.reset(AKApp::Get()->keyboard().focus()->keyboardFocus());
        s_compositionsEnded = client->compositionsEnded();
        zwp_text_input_v3_enable(s_textInput);
    }
    else if (context == s_context && caret == s_caret)
        return;

    if (!password && (enable || context != s_context))
    {
        zwp_text_input_v3_set_surrounding_text(s_textInput, context.text.c_str(), Int32(context.caret), Int32(context.anchor));
        zwp_text_input_v3_set_text_change_cause(s_textInput, inputMethodCause || client->changedByInput() ?
            ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD : ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_OTHER);
    }

    if (enable)
        zwp_text_input_v3_set_content_type(s_textInput, hints, purpose);

    if (enable || caret != s_caret)
        zwp_text_input_v3_set_cursor_rectangle(s_textInput, caret.x(), caret.y(), caret.width(), caret.height());

    s_context = context;
    s_caret = caret;
    s_hints = hints;
    s_purpose = purpose;
    zwp_text_input_v3_commit(s_textInput);
}

static void Enter(void *, zwp_text_input_v3 *, wl_surface *surface)
{
    // Everything has to be told again
    s_enabled = false;
    s_node.reset();
    s_surface = surface;
}

static void Leave(void *, zwp_text_input_v3 *, wl_surface *)
{
    Disable();
    s_surface = nullptr;
    s_pending = {};
}

static void Preedit(void *, zwp_text_input_v3 *, const char *text, Int32 begin, Int32 end)
{
    s_pending.preedit = text ? text : "";
    s_pending.preeditBegin = begin;
    s_pending.preeditEnd = end;
}

static void Commit(void *, zwp_text_input_v3 *, const char *text)
{
    s_pending.commit = text ? text : "";
}

static void DeleteSurrounding(void *, zwp_text_input_v3 *, UInt32 before, UInt32 after)
{
    s_pending.deleteBefore = before;
    s_pending.deleteAfter = after;
}

static void Done(void *, zwp_text_input_v3 *, UInt32)
{
    const auto edit { std::move(s_pending) };
    s_pending = {};

    // For the field the compositor knows of, if it's still the one being edited
    AKTextInputClient *client { ClientFor(s_surface) };

    if (!s_enabled || !IsCurrent(client))
        return;

    client->applyInput(edit);
    SyncState(true);
}

// Version 1 is bound: these are never sent
static void Action(void *, zwp_text_input_v3 *, UInt32, UInt32) {}
static void Language(void *, zwp_text_input_v3 *, const char *) {}
static void PreeditHint(void *, zwp_text_input_v3 *, UInt32, UInt32, UInt32) {}

static const zwp_text_input_v3_listener Listener {
    .enter = &Enter,
    .leave = &Leave,
    .preedit_string = &Preedit,
    .commit_string = &Commit,
    .delete_surrounding_text = &DeleteSurrounding,
    .done = &Done,
    .action = &Action,
    .language = &Language,
    .preedit_hint = &PreeditHint
};

// Both the global and the seat are needed (either may come first)
static void Make() noexcept
{
    auto app { MApp::Get() };

    if (!s_manager || !app || !app->wl.seat || s_textInput)
        return;

    s_textInput = zwp_text_input_manager_v3_get_text_input(s_manager, app->wl.seat);
    zwp_text_input_v3_add_listener(s_textInput, &Listener, nullptr);
}

bool MTextInput::Bind(wl_registry *registry, UInt32 name, const char *interface, UInt32) noexcept
{
    if (s_manager || strcmp(interface, zwp_text_input_manager_v3_interface.name) != 0)
        return false;

    // Not 2: the position of the caret would only be applied with the next commit of the surface, and it's known after it
    s_manager = static_cast<zwp_text_input_manager_v3*>(wl_registry_bind(registry, name, &zwp_text_input_manager_v3_interface, 1));
    Make();
    return true;
}

void MTextInput::SeatBound() noexcept
{
    Make();
}

void MTextInput::Sync() noexcept
{
    if (s_textInput && s_surface)
        SyncState(false);
}
