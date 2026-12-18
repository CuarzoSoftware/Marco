#ifndef MMENUVIEW_H
#define MMENUVIEW_H

#include <vector>
#include <CZ/Marco/Marco.h>
#include <CZ/Marco/Nodes/MMenuItem.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>
#include <CZ/Core/CZSignal.h>
#include <CZ/Core/CZWeak.h>

/**
 * @brief A vertical list of menu rows (MMenuItem) with a macOS-style selection outline.
 *
 * Reusable inside any surface: an MMenu, an MTooltip, ... Add items by parenting them to the view.
 * Dividers with nothing to separate are hidden automatically, and the shortcuts are lined up.
 */
class CZ::MMenuView : public AKContainer
{
public:
    /** @brief Creates an empty menu view, added to @p parent. */
    MMenuView(AKNode *parent = nullptr) noexcept;

    /// Selects (hovers) an item, or clears the selection with nullptr. Disabled items aren't selected.
    void setActiveItem(MMenuItem *item) noexcept;

    /**
     * @brief Nothing selected or highlighted any more, e.g. once its menu is hidden: no row is
     *        left looking hovered the next time it's shown.
     *
     * Unlike setActiveItem(nullptr), also while an item blinks (see activate()): its click still
     * runs, without lighting it again.
     */
    void clearSelection() noexcept;

    /** @brief The selected (hovered) item, or `nullptr`. */
    MMenuItem *activeItem() const noexcept { return m_activeItem; }

    /// Dims the selection outline while an item is being pressed.
    void setOutlinePressed(bool pressed) noexcept;

    /** @brief The measures of the rows, also of the ones added later. */
    void setStyle(const MMenuStyle &style) noexcept;
    const MMenuStyle &style() const noexcept { return m_style; }

    /// The rows that can be selected, in order (not dividers, hidden or disabled ones).
    std::vector<MMenuItem*> selectableItems() const noexcept;

    /// Selects the row @p by rows after (or before) the active one, or the first (last) if none is.
    /// From one end it goes to the other.
    void moveActiveItem(int by) noexcept;

    /// Whether leaving the view with the pointer clears the selection (true by default).
    void setClearsOnLeave(bool clears) noexcept { m_clearsOnLeave = clears; }

    /// Shows the dividers which separate something and lines the shortcuts up. Done when rows are
    /// added, removed, hidden or changed.
    void refresh() noexcept;

    /// Reserves a leading gutter in every item for check marks (keeps titles aligned).
    void setCheckGutter(bool enabled) noexcept;

    /** @brief Whether the check gutter is reserved, see setCheckGutter(). */
    bool checkGutter() const noexcept { return m_checkGutter; }

    /**
     * @brief Activates @p item like a click: its highlight blinks once (like macOS: off, then on
     *        again for a moment), then its onClicked runs and onItemActivated is emitted.
     *
     * Hovering other items does nothing meanwhile. Safe if the menu goes away during the blink.
     */
    void activate(MMenuItem *item) noexcept;

    /// Whether an item is blinking before being activated (see activate()).
    bool activating() const noexcept { return m_activating; }

    /// Emitted after an item is activated (clicked).
    CZSignal<MMenuItem*> onItemActivated;

    /// Emitted when the selected (hovered) item changes, `nullptr` if none (see setActiveItem()).
    CZSignal<MMenuItem*> onActiveItemChanged;

    /** @brief The rounded highlight drawn behind the active item. */
    AKRoundSolidColor selectionOutline;

protected:
    void pointerLeaveEvent(const CZPointerLeaveEvent &event) override;

private:
    CZWeak<MMenuItem> m_activeItem;
    bool m_checkGutter { false };
    bool m_activating { false };
    UInt32 m_selectionSerial { 0 }; // Changed by clearSelection(): an ongoing blink stops lighting
    bool m_clearsOnLeave { true };
    MMenuStyle m_style {};
};

#endif // MMENUVIEW_H
