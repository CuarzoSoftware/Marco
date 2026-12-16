#ifndef CZ_MPANELWINDOW_H
#define CZ_MPANELWINDOW_H

#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Nodes/AKWindowButtonGroup.h>

/**
 * @brief A window with a blurred background and a title bar of its own, for panels and editors
 *        (like macOS's Get Info windows and inspectors).
 *
 * [titleBar: windowButtons, the title, titleTrailing]
 * [the app's nodes: a column, below the title bar]
 *
 * Its background is what's behind it, blurred (vibrancy, the Popover material), or the window
 * background color where the compositor doesn't blur. The window is dragged by its title bar.
 *
 * Add the content to the window itself (it's a column) and give it a size, as with any MToplevel.
 * For questions and messages see MDialog.
 */
class CZ::MPanelWindow : public MToplevel
{
public:
    static constexpr SkScalar TitleBarHeight { 28.f };

    /** @brief Creates the window (unmapped) with @p title, see setPanelTitle(). */
    MPanelWindow(const std::string &title = "") noexcept;

    /** @brief Sets the title shown in the title bar, and the window's (setTitle()). */
    void setPanelTitle(const std::string &title) noexcept;

    /**
     * @brief Whether the title is in the middle of the window (the default), or right after the
     *        window buttons.
     */
    void setTitleCentered(bool centered) noexcept;
    bool titleCentered() const noexcept { return m_centered; }

    /**
     * @brief The width of both sides of a centered title: the window buttons' and titleTrailing's.
     *        By default, the buttons' width. Wider, to put a control in titleTrailing.
     */
    void setTitleSideWidth(SkScalar width) noexcept;

    /** @brief Closes it (unmaps it) with Escape. Off by default. */
    void setClosesOnEscape(bool closes) noexcept { m_closesOnEscape = closes; }
    bool closesOnEscape() const noexcept { return m_closesOnEscape; }

    /** @brief What's behind the window, blurred. */
    MVibrancyView background { this };

    /** @brief The title bar: a row TitleBarHeight tall, which moves the window. */
    AKContainer titleBar { YGFlexDirectionRow, false, this };
    AKContainer titleLeading { YGFlexDirectionRow, false, &titleBar };
    AKWindowButtonGroup windowButtons { &titleLeading };
    AKContainer titleBox { YGFlexDirectionRow, false, &titleBar };
    AKText titleText { "", &titleBox };

    /** @brief At the end of the title bar, its content aligned to the right (see setTitleSideWidth()). */
    AKContainer titleTrailing { YGFlexDirectionRow, false, &titleBar };

protected:
    void keyboardKeyEvent(const CZKeyboardKeyEvent &e) override;

private:
    /// @cond INTERNAL
    bool m_centered { true }, m_closesOnEscape { false };
    /// @endcond
};

#endif // CZ_MPANELWINDOW_H
