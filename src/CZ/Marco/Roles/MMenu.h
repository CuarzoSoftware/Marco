#ifndef MMENU_H
#define MMENU_H

#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/Marco/Nodes/MMenuView.h>
#include <CZ/Marco/Nodes/MMenuAction.h>
#include <CZ/AK/Nodes/AKFontIcon.h>
#include <CZ/AK/Nodes/AKSearchField.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/CZListener.h>
#include <functional>
#include <memory>
#include <vector>

/**
 * @brief A popup menu with a vibrancy background and rounded corners, like macOS's.
 *
 * While it is open the keys are its own, and don't reach the window below: up and down
 * select its items (Home and End the first and last one), Return and Space activate the one selected,
 * right and left enter and leave its submenu, and Escape leaves it too or closes the menu.
 *
 * Its content is an MMenuView (view, the slot). Build it with addAction(), addMenu() and addDivider()
 * (owned by the menu, see clear()) and open it under a node with popup(). Activating an item closes
 * it (and the menus it was opened from, if it's a submenu).
 *
 * A search field can go atop the items (addSearchField(), like the one in macOS's Help menu): it
 * has the keyboard while the menu is open.
 *
 * Taller than the screen, the compositor gives it a smaller height (popup() lets it, ResizeY): like
 * macOS's, its items then scroll, with arrows at the top and/or bottom (where there's more) that
 * scroll while hovered, and with the mouse wheel / touchpad.
 *
 * @code
 * MMenu menu;
 * menu.addAction("Auto-Join", []{ ... }).setChecked(true);
 * menu.addDivider();
 * menu.addAction("Forget This Network…", []{ ... });
 * menu.popup(button, &event); // e.g. from the button's click
 * @endcode
 */
class CZ::MMenu : public MPopup
{
public:
    MMenu() noexcept;
    ~MMenu();

    static constexpr Int32 Padding { 5 }; ///< Around the items
    static constexpr Int32 ScrollArrowHeight { 18 }; ///< The scroll arrows, see the class description
    static constexpr SkScalar ScrollSpeed { 450.f };  ///< Px per second while an arrow is hovered

    /** @brief Adds an item (owned by the menu) running @p onClicked when activated. */
    MMenuAction &addAction(const std::string &text, std::function<void()> onClicked = {}, bool enabled = true) noexcept;

    /**
     * @brief Adds an item that opens a submenu (owned by the menu), returned to fill it.
     *
     * Like macOS's: the item shows a chevron, and hovering it opens the submenu at its right (at
     * its left if there's no room), its first item level with it. Hovering another item closes it.
     * Activating one of its items closes it and this menu.
     */
    MMenu &addMenu(const std::string &text, bool enabled = true) noexcept;

    /**
     * @brief Adds a divider line (owned by the menu), with the @p title of the items below it if it
     *        isn't empty. Without one, not at the beginning, nor after another one.
     */
    void addDivider(const std::string &title = "") noexcept;

    /**
     * @brief Adds a search field atop the items (owned by the menu), returned to follow what's
     *        typed (AKSearchField::onTextChanged), like the one in macOS's Help menu.
     *
     * It has the keyboard while the menu is open, so typing goes to it. Up and down still select
     * the items, Return activates the one selected and Escape closes the menu; left, right, Home,
     * End and Space edit its text while it has some (else they're the menu's, e.g. to enter a
     * submenu). Hide items as the text changes to filter them (hidden ones aren't selected).
     * Only one: another call returns the same field.
     */
    AKSearchField &addSearchField(const std::string &placeholder = "Search") noexcept;

    /** @brief The field added with addSearchField(), or nullptr. */
    AKSearchField *searchField() const noexcept { return m_searchField.get(); }

    /**
     * @brief Shows what's typed in the search field (see addSearchField()) in a submenu, as if the
     *        field was an item: at its right, its first row level with it, while there's text.
     *
     * @p fill is called each time the text changes (and isn't empty) with the submenu, emptied, to
     * add the matches to (e.g. with addAction()); left empty, it isn't shown. Its first row is selected:
     * up and down move in it and Return activates the one selected, while the keyboard stays in
     * the field. Escape clears the text. Hovering another item hides it until something is typed.
     * nullptr: the text only filters the menu's own items (hide them in onTextChanged).
     */
    void setSearchResults(std::function<void(MMenu &results, const std::string &text)> fill) noexcept;

    /** @brief Removes the items added with addAction(), addMenu(), addDivider() and addSearchField() (and setSearchResults()). */
    void clear() noexcept;

    /**
     * @brief Opens it below @p anchor (a node of another surface), left-aligned with it (flipped or
     *        slid if there's no room).
     *
     * Called from a click on @p anchor whose press closed this menu (the user clicked the button
     * again while it was open), it does nothing: the button toggles the menu. Not when @p grab is
     * a key.
     *
     * @param grab The input event that opened it (e.g. a button press), for the popup grab.
     */
    void popup(const AKNode &anchor, const CZInputEvent *grab = nullptr) noexcept;

    /**
     * @brief Opens it as a context menu, its corner at @p pos (the coordinates of @p parent, e.g.
     *        the pointer's), flipped or slid if it doesn't fit. It isn't opened if it's empty.
     *
     * A press closes the window's popups after its views got it: from one, use MToplevel::showMenu().
     */
    void popupAt(MSurface &parent, SkPoint pos, const CZInputEvent *grab = nullptr) noexcept;

    /**
     * @brief Shows the rows of @p content, made elsewhere, instead of the ones added to the menu
     *        (nullptr: none again). The menu doesn't own it: it's only moved into it.
     *
     * E.g. to show the rows of many menus in a single one, like Firmament does with the apps'.
     */
    void setContent(MMenuView *content) noexcept;

    /** @brief The rows it shows: the ones of setContent(), or view. */
    MMenuView &content() noexcept;

    /// Selects the first item, as if it was opened with the keyboard.
    void selectFirst() noexcept;

    /// @cond INTERNAL
    /// A key for the menu, or for the submenu where the selection is. Returns whether it was used.
    bool handleKey(const CZKeyboardKeyEvent &event) noexcept;

    /// A key that went to the window below it, as if the menu had the keyboard.
    void typed(const CZKeyboardKeyEvent &event) noexcept { keyboardKeyEvent(event); }
    /// @endcond

    /// Scrolls (if it scrolls, see the class description) so @p node (inside view) is shown whole.
    void scrollToShow(const AKNode &node) noexcept;

    /// @cond INTERNAL
    class Imp;
    Imp *imp() const noexcept;
    /// @endcond

protected:
    /// @name Submenus and closing
    /// For menus whose submenus aren't made with addMenu() (e.g. they have to be asked for first).
    /// @{

    /** @brief Another item is selected (nullptr: none). Opens its submenu, if it has one, and closes the others. */
    virtual void activeItemChanged(MMenuItem *item) noexcept;

    /** @brief Whether @p item opens a submenu. */
    virtual bool hasSubmenu(const MMenuItem &item) const noexcept;

    /** @brief The submenu open now, or nullptr. */
    virtual MMenu *shownSubmenu() const noexcept;

    /** @brief Opens the submenu of @p item, if it isn't, and selects its first item (right or Return). */
    virtual void enterSubmenu(MMenuItem &item) noexcept;

    /** @brief Closes the submenu open, back to its item (left or Escape). */
    virtual void leaveSubmenu() noexcept;

    /** @brief Left (-1) or right (1) where there's no submenu to leave or enter, e.g. to go to the next menu of a bar. */
    virtual void moveOut(int direction, const CZKeyboardKeyEvent &event) noexcept;

    /** @brief An item was activated, or Escape with no submenu to leave: closes this menu and the ones it was opened from. */
    virtual void dismiss() noexcept;
    /// @}

    void keyboardKeyEvent(const CZKeyboardKeyEvent &event) override;
    void assignedRectChanged() override;

    /// @cond INTERNAL
    void onUpdate() noexcept override;
    /// @endcond
    void pointerScrollEvent(const CZPointerScrollEvent &event) override;

    MVibrancyView m_vibrancy { this };

public:
    /** @brief The items (the slot: nodes added to the menu go here). */
    MMenuView view { this };

private:
    // A scroll arrow (top or bottom), scrolling while hovered
    class ScrollArrow final : public AKContainer
    {
    public:
        ScrollArrow(bool up, AKNode *parent) noexcept;
        AKFontIcon icon;
        std::function<void(bool)> onHoverChanged;
    protected:
        void pointerEnterEvent(const CZPointerEnterEvent &event) override;
        void pointerLeaveEvent(const CZPointerLeaveEvent &event) override;
    };

    /// Shows the items from @p offset (clamped), the arrows where there's more.
    void setScrollOffset(SkScalar offset) noexcept;
    void scrollTick() noexcept;

    AKContainer m_clip { YGFlexDirectionColumn, true, this }; // The view, scrolled inside it
    ScrollArrow m_upArrow { true, this }, m_downArrow { false, this };
    std::unique_ptr<CZTimer> m_scrollTimer; // While an arrow is hovered
    CZListener *m_mappedScroll, *m_mappedFocus; // Deleted before the members they use
    SkScalar m_scrollOffset { 0.f };
    Int32 m_scrollDirection { 0 };          // -1 up, 1 down, 0 none
    bool m_scrolling { false };              // Ticking (m_scrollTimer is one-shot, restarted each tick)
    UInt64 m_lastScrollMs { 0 };

    // What the items needed the last time it was looked at while shown: when that changes (items
    // added, removed, hidden or renamed meanwhile) the menu is sized again (see onUpdate())
    SkISize m_contentSize { -1, -1 };

    std::vector<std::unique_ptr<AKNode>> m_items;
    std::unique_ptr<AKSearchField> m_searchField; // See addSearchField()
    std::unique_ptr<MMenu> m_searchResults;       // See setSearchResults()
    std::function<void(MMenu&, const std::string&)> m_fillSearchResults;
    void updateSearchResults() noexcept;
    std::vector<std::unique_ptr<MMenu>> m_submenus; // See addMenu()
    CZWeak<MMenuView> m_content;                    // See setContent()
    CZListener *m_contentActivated { nullptr }, *m_contentActive { nullptr }; // On it: gone with it
    bool hasContent() const noexcept;
    CZWeak<MMenu> m_parentMenu;                     // It's a submenu of it

    /// Shows the submenu of @p item (if it has one, see addMenu()), and hides the others.
    void showSubmenu(MMenuItem *item) noexcept;
    std::unique_ptr<Imp> m_imp;
};

#endif // MMENU_H
