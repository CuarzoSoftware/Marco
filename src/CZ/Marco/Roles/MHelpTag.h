#ifndef MHELPTAG_H
#define MHELPTAG_H

#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <string>

/**
 * @brief The small tag macOS shows over a control the pointer rests on (a help tag): its name,
 *        and its key (dimmer) after it. Pale yellow with black text, as the classic help tags and
 *        Logic Pro's, in light and dark mode alike (setColors() changes them).
 *
 * It's purely visual: a popup without a grab, so it never gets the keyboard focus, and with an
 * empty input region, so the pointer goes through it (the control below keeps the pointer focus).
 *
 * Call rest() on every pointer move over a control that has one: it hides the tag and shows it
 * again once the pointer stays still for DelayMs, below and right of it. hide() when the pointer
 * leaves or presses.
 *
 * @code
 * void MyButton::pointerMoveEvent(const CZPointerMoveEvent &e) { tag.rest(*this, "Pointer Tool", "T"); }
 * void MyButton::pointerLeaveEvent(const CZPointerLeaveEvent &e) { tag.hide(); }
 * @endcode
 */
class CZ::MHelpTag : public MPopup
{
public:
    static constexpr UInt32 DelayMs { 1000 }; ///< How long the pointer must stay still
    static constexpr Int32 OffsetY { 18 };     ///< Below the pointer's hotspot (past the arrow)

    MHelpTag() noexcept;

    /**
     * @brief The pointer moved over @p node (or is over it): hides the tag, then shows @p text and
     *        @p shortcut after DelayMs without moves.
     */
    void rest(const AKNode &node, const std::string &text, const std::string &shortcut = {}) noexcept;

    /// Hides it, and cancels showing it.
    void hide() noexcept;

    static constexpr SkColor DefaultFill { 0xFFFEFEC9 }; ///< The classic help tag yellow

    /// Its background, its text and its key's color.
    void setColors(CZAdaptiveColor fill, CZAdaptiveColor text, CZAdaptiveColor key) noexcept;

    /// The text shown (or to show).
    const std::string &text() const noexcept { return m_label.text(); }

private:
    void show() noexcept;
    AKText m_label;
    AKText m_key;
    CZTimer m_timer;
    CZWeak<MSurface> m_target; // The window the pointer rests on
    SkIPoint m_pos {};         // Where, in its coordinates
};

#endif // MHELPTAG_H
