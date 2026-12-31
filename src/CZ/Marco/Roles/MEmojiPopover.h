#ifndef CZ_MEMOJIPOPOVER_H
#define CZ_MEMOJIPOPOVER_H

#include <CZ/Marco/Roles/MPopover.h>
#include <CZ/AK/Nodes/AKEmojiPicker.h>
#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <memory>

/**
 * @brief The emojis, next to the caret of a text field: what Ctrl+Super+Space shows, like macOS's ⌃⌘Space.
 *
 * Marco shows it by itself for all text fields (see AKCoreTextEditor::showEmojiPicker()). The emojis
 * clicked are inserted in the text, and it stays open for more. It closes with Enter (which inserts
 * the selected one), Escape, the shortcut again, a click elsewhere, or when the field isn't being
 * edited anymore.
 *
 * It's a popup without a grab, so its window keeps the keyboard and the field is still being edited:
 * many (e.g. the one that renames a file) end when they lose it. Marco sends it the keys (TakeKey()).
 */
class CZ::MEmojiPopover : public MPopover
{
public:
    /** @brief The one Marco shows (never destroyed: it may outlive the windows). */
    static MEmojiPopover &Shared() noexcept;

    /** @brief Shows it for @p editor, below its caret (above if it doesn't fit). */
    void show(AKCoreTextEditor &editor) noexcept;

    /** @brief The text field the emoji is for, or `nullptr`. */
    AKCoreTextEditor *editor() const noexcept { return m_editor; }

    /// @cond INTERNAL
    /** @brief A key the window with the keyboard got: used if the popover is open over it. */
    static bool TakeKey(const CZKeyboardKeyEvent &event) noexcept;
    /** @brief Whether it's open, that is, if TakeKey() would use a key. */
    static bool TakesKeys() noexcept;
    /// @endcond

    AKEmojiPicker picker { &content };

private:
    MEmojiPopover() noexcept;
    void close() noexcept;
    void released() noexcept;

    CZWeak<AKCoreTextEditor> m_editor;
    std::unique_ptr<CZObject> m_watcher; // Owns the listeners of the editor's signals
    bool m_inserting { false };
    bool m_opening { false }; // Not mapped again yet: being unmapped before isn't closing it
    CZKeyboardKeyEvent m_key; // The one held, repeated by m_repeat
    CZTimer m_repeat;
};

#endif // CZ_MEMOJIPOPOVER_H
