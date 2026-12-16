#ifndef MMENUITEM_H
#define MMENUITEM_H

#include <CZ/Marco/Marco.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/skia/core/SkFontStyle.h>
#include <functional>

/**
 * @brief The measures of a menu's rows (see MMenuView::setStyle()), multiplied by scale.
 *
 * Change scale for menus on screens whose interface is shown larger (e.g. the menu bar's).
 */
struct CZ::MMenuStyle
{
    SkScalar scale             { 1.f };
    SkScalar fontSize          { 13.f };
    int      fontWeight        { SkFontStyle::kNormal_Weight };
    SkScalar paddingTop        { 3.f };
    SkScalar paddingBottom     { 4.f };
    SkScalar paddingHorizontal { 10.f };
    SkScalar gap               { 6.f }; ///< Between the icon, the text and the shortcut
    SkScalar iconSize          { 16.f };
    bool operator==(const MMenuStyle &) const noexcept = default;
};

/**
 * @brief Base class for the rows of an MMenuView (actions, dividers, ...).
 *
 * Hovering an item makes it the view's active item (selection outline), and releasing the left
 * button over an enabled item activates it: onClicked is invoked and the view emits
 * MMenuView::onItemActivated (owners typically close the menu then).
 */
class CZ::MMenuItem : public AKContainer
{
public:
    /** @brief Creates an item, added to @p parent (usually an MMenuView). */
    MMenuItem(AKNode *parent = nullptr) noexcept;

    /// Called by the view when the item gains/loses the selection.
    virtual void setHover(bool hover) noexcept { CZ_UNUSED(hover) }

    /// Whether the item can be selected and activated.
    virtual bool enabled() const noexcept { return true; }

    /// Shows/hides the leading gutter reserved for check marks (see MMenuView::setCheckGutter()).
    virtual void setCheckGutterVisible(bool visible) noexcept { CZ_UNUSED(visible) }

    /// The menu it opens while hovered (see MMenu::addMenu()), `nullptr` if none. Clicking such an
    /// item doesn't activate it.
    virtual MMenu *submenu() const noexcept { return nullptr; }

    /**
     * @brief Hides the row without removing it (e.g. an app hid it for now).
     *
     * Unlike setVisible(), dividers with nothing to separate then are hidden too.
     */
    void setHidden(bool hidden) noexcept;
    bool hidden() const noexcept { return m_hidden; }

    /// Its measures changed (its view's, see MMenuView::setStyle()). Subclasses call the base and set theirs.
    virtual void applyStyle(const MMenuStyle &style) noexcept;

    /// The view this item belongs to, if any.
    MMenuView *menuView() const noexcept;

    /// Invoked when the item is activated.
    std::function<void()> onClicked;

protected:
    /**
     * @brief Subclasses call this at the end of their constructor.
     *
     * The view refreshes its rows (divider visibility, check gutter) when a child is added, but a
     * row is added from the AKNode constructor, before it is fully built, so the view can't yet see
     * what kind of row it is. This refreshes it again once it can.
     */
    void itemReady() noexcept;
    void pointerEnterEvent(const CZPointerEnterEvent &event) override;
    void pointerButtonEvent(const CZPointerButtonEvent &event) override;

private:
    bool m_hidden { false };
};

#endif // MMENUITEM_H
