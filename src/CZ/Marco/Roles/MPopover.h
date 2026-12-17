#ifndef CZ_MPOPOVER_H
#define CZ_MPOPOVER_H

#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/AK/Nodes/AKContainer.h>

/**
 * @brief A panel of controls that pops up from a button, like macOS's popovers (e.g. Preview's
 *        color and shape style pickers, Safari's downloads).
 *
 * Its background is blurred (vibrancy, the Popover material), or the window background color
 * where the compositor doesn't blur, with rounded corners and a shadow. The app adds its controls
 * to content (a padded column), which sizes the popover.
 *
 * Open it under a node with popup() (usually from a click, whose event grabs it: clicking outside
 * closes it, as does Escape). It stays open while the user uses its controls; the app closes it
 * with setMapped(false) when a choice ends it (e.g. a color was picked).
 *
 * @code
 * MPopover popover;
 * AKSlider slider { &popover.content };
 * slider.layout().setWidth(200.f);
 * button.onClick.subscribe(&popover, [&](const CZPointerButtonEvent &e){ popover.popup(button, &e); });
 * @endcode
 */
class CZ::MPopover : public MPopup
{
public:
    /** @brief Creates the popover (unmapped). */
    MPopover() noexcept;

    static constexpr SkScalar Padding { 12.f }; ///< Around content

    /**
     * @brief Opens it below @p anchor (centered on it; above if it doesn't fit), grabbing the
     *        pointer with @p grab (usually the click that opened it): clicking outside closes it.
     *
     * Called from a click on @p anchor whose press closed this popover (the user clicked the
     * button again while it was open), it does nothing: the button toggles the popover. Not when
     * @p grab is a key.
     */
    void popup(const AKNode &anchor, const CZInputEvent *grab = nullptr) noexcept;

    /**
     * @brief Opens it beside @p rect (the coordinates of @p parent's content, e.g. an event in a
     *        calendar): at its right or left, or at the other side if it doesn't fit there.
     *
     * It grabs the pointer and the keyboard with the latest input (AKApp::latestInput()), unless
     * @p grab is false: without a grab its fields can't be typed in.
     */
    void popupBeside(MSurface &parent, const SkIRect &rect, bool right = true, bool grab = true) noexcept;

    /**
     * @brief Makes @p scroll (inside content) as tall as its content, so the popover fits it, but
     *        shorter (it scrolls) if the screen isn't tall enough.
     *
     * Its content has to be in a single container, the scroll view's only child. nullptr: none.
     */
    void setFittedScroll(AKScroll *scroll) noexcept;

    /** @brief Where the app adds its controls (a column, padded by Padding). */
    AKContainer content { YGFlexDirectionColumn, false, this };

protected:
    void keyboardKeyEvent(const CZKeyboardKeyEvent &e) override;

    /**
     * @brief Sizes it by its content again when that changes while it's shown.
     *
     * Marco keeps a mapped popup at the size the compositor assigned: when nodes are added,
     * removed or shown/hidden meanwhile, the popover asks for the size they need (and is
     * positioned again, see MPopup).
     */
    void onUpdate() noexcept override;

private:
    /// @cond INTERNAL
    MVibrancyView m_vibrancy { this };
    AKScroll *m_scroll { nullptr };
    SkISize m_contentSize { -1, -1 }; // Of the content when last sized (-1: not shown)
    /// @endcond
};

#endif // CZ_MPOPOVER_H
