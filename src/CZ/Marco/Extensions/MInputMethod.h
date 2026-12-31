#ifndef CZ_MINPUTMETHOD_H
#define CZ_MINPUTMETHOD_H

#include <CZ/Marco/Marco.h>
#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZSignal.h>
#include <memory>
#include <string>

/**
 * @brief Writes in the text fields of other apps (input-method-unstable-v2), e.g. for a picker of emojis or an on-screen
 *        keyboard.
 *
 * It's told when a text field can be written in (active()), and what it writes goes there. Only while active() it can
 * also take the keyboard (grabKeyboard()), and show MInputPopup surfaces next to the field's cursor.
 *
 * Compositors usually allow a single one at a time (see onUnavailable). Crystals lets cz-text-input's wait next to the
 * user's (e.g. IBus), and makes it active() when it's asked for: finish() gives the turn back.
 */
class CZ::MInputMethod : public CZObject
{
public:
    /** @brief Whether the compositor allows this app to have one. */
    static bool Supported() noexcept;

    /** @brief Asks the compositor to be an input method. Needs an MApp, which must outlive it. */
    MInputMethod() noexcept;
    ~MInputMethod() noexcept;

    /** @brief Whether there's a text field to write in. */
    bool active() const noexcept;

    /** @brief Inserts text in the field. */
    void commit(const std::string &text) noexcept;

    /**
     * @brief Takes the keyboard while it's active(): keys emit onKey instead of reaching the app with the field.
     *
     * They repeat while held, and the keymap (CZCore::keymap()) is up to date when they're emitted.
     */
    void grabKeyboard() noexcept;

    /** @brief The keyboard is for the app with the field again. */
    void releaseKeyboard() noexcept;

    /** @brief It's done with the field: it stops being active(), and waits for another turn. Its popups are unmapped. */
    void finish() noexcept;

    /** @brief active() changed. */
    CZSignal<> onActiveChanged;

    /** @brief The text, or where its cursor is, was changed by something else than an input method (e.g. a click). */
    CZSignal<> onTextChanged;

    /** @brief A key was pressed, released or repeated, see grabKeyboard(). */
    CZSignal<const CZKeyboardKeyEvent&> onKey;

    /** @brief The compositor has another one, or discarded this one: it's never active(). */
    CZSignal<> onUnavailable;

    /// @cond INTERNAL
    class Imp;
    Imp *imp() const noexcept { return m_imp.get(); }
    /// @endcond

private:
    std::unique_ptr<Imp> m_imp;
};

#endif // CZ_MINPUTMETHOD_H
