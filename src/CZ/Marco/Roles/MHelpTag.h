#ifndef MHELPTAG_H
#define MHELPTAG_H

#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <functional>
#include <string>
#include <utility>

/**
 * @brief The small tag macOS shows over a control the pointer rests on (a help tag): its name,
 *        and its key (dimmer) after it. Pale yellow with black text, as the classic help tags and
 *        Logic Pro's, in light and dark mode alike (setColors() changes them).
 *
 * It's purely visual: a popup without a grab, so it never gets the keyboard focus, and with an
 * empty input region, so the pointer goes through it (the control below keeps the pointer focus).
 *
 * The simplest way: give controls one with Set() (or SetDynamic()). Marco then shows the shared tag
 * (Shared()) by itself: once the pointer rests DelayMs on a control that has one (or on a child of
 * it), and hides it when the pointer moves, leaves the window, or a button or a key is pressed (not
 * again until it moves).
 *
 * @code
 * MHelpTag::Set(&zoomInButton, "Zoom In", "⌃+");
 * MHelpTag::SetDynamic(&toolButton, [this]{ return std::pair { toolName(), toolKey() }; });
 * @endcode
 *
 * Or by hand: call rest() on every pointer move over a control that has one: it hides the tag and
 * shows it again once the pointer stays still for DelayMs, below and right of it. hide() when the
 * pointer leaves or presses.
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

    /// A tag's text and its key (empty if none).
    using Tip = std::pair<std::string, std::string>;

    /**
     * @brief Gives @p node a help tag: @p text, and its key @p shortcut (e.g. "⌃+"). Empty text
     *        removes it. Shown by Marco (see the class description), also over its children.
     */
    static void Set(AKNode *node, std::string text, std::string shortcut = {}) noexcept;

    /// A help tag that changes (asked each time it's about to be shown); an empty text: none now.
    static void SetDynamic(AKNode *node, std::function<Tip()> tip) noexcept;

    /// The tag Marco shows for Set() (never destroyed: it may outlive the windows).
    static MHelpTag &Shared() noexcept;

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
