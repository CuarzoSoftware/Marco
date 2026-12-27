#include <CZ/Marco/Nodes/MMenuView.h>
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/Events/CZPointerLeaveEvent.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Marco/Nodes/MMenuItem.h>
#include <CZ/Marco/Nodes/MMenuDivider.h>
#include <CZ/AK/AKTheme.h>

#include <CZ/Marco/Nodes/MMenuAction.h>
#include <algorithm>
#include <cmath>

using namespace CZ;

MMenuView::MMenuView(AKNode *parent) noexcept :
    AKContainer(YGFlexDirectionColumn, false, parent),
    selectionOutline(AKTheme::SystemBlue.light(), CZBorderRadius::Make(4))
{
    userCaps.add(UCTouchHold); // It's like holding the button: the item is chosen when it's released
    layout().setAlignItems(YGAlignStretch);
    layout().setMinWidth(160.f);

    selectionOutline.setPassive();
    selectionOutline.layout().setPositionType(YGPositionTypeAbsolute);

    onChildAdded.subscribe(this, [this](AKNode *node, AKNode *){
        if (auto *item { dynamic_cast<MMenuItem*>(node) })
            item->applyStyle(m_style);

        refresh();
    });
    onChildRemoved.subscribe(this, [this](AKNode *){ refresh(); });
}

void MMenuView::setStyle(const MMenuStyle &style) noexcept
{
    if (m_style == style)
        return;

    m_style = style;
    selectionOutline.setBorderRadius(CZBorderRadius::Make(Int32(std::round(4.f * style.scale))));

    for (AKNode *child : children())
        if (auto *item { dynamic_cast<MMenuItem*>(child) })
            item->applyStyle(style);

    refresh();
}

void MMenuView::refresh() noexcept
{
    // A divider is shown if there's a row before it, since the last one shown, and another after it.
    // With a title, always (without its line at the top and bottom)
    std::vector<MMenuItem*> items;
    MMenuItem *last { nullptr }; // That isn't a divider

    for (AKNode *child : children())
        if (auto *item { dynamic_cast<MMenuItem*>(child) })
        {
            items.push_back(item);

            if (!item->hidden() && !dynamic_cast<MMenuDivider*>(item))
                last = item;
        }

    bool any { false }, sinceDivider { false }, after { last != nullptr };
    SkScalar shortcuts { 0.f };

    for (MMenuItem *item : items)
    {
        item->setCheckGutterVisible(m_checkGutter);

        if (auto *divider { dynamic_cast<MMenuDivider*>(item) })
        {
            const bool shown { !divider->hidden() && (divider->title || (sinceDivider && after)) };
            divider->setVisible(shown);
            divider->line.setVisible(any && after);

            if (shown)
                sinceDivider = false;
        }
        else if (!item->hidden())
        {
            any = sinceDivider = true;

            if (item == last)
                after = false;

            if (auto *action { dynamic_cast<MMenuAction*>(item) }; action && action->shortcut)
                shortcuts = std::max(shortcuts, action->shortcut->naturalWidth());
        }
    }

    // All as wide as the widest one: they start at the same place
    for (MMenuItem *item : items)
        if (auto *action { dynamic_cast<MMenuAction*>(item) }; action && action->shortcut)
            action->shortcut->setColumnWidth(shortcuts);
}

std::vector<MMenuItem*> MMenuView::selectableItems() const noexcept
{
    std::vector<MMenuItem*> items;

    for (AKNode *child : children())
        if (auto *item { dynamic_cast<MMenuItem*>(child) }; item && item->visible() && item->enabled())
            items.push_back(item);

    return items;
}

void MMenuView::moveActiveItem(int by) noexcept
{
    const auto items { selectableItems() };

    if (items.empty() || by == 0)
        return;

    const auto it { std::find(items.begin(), items.end(), activeItem()) };
    const std::ptrdiff_t size { std::ptrdiff_t(items.size()) };
    const std::ptrdiff_t to { it == items.end() ? (by > 0 ? by - 1 : size + by) : it - items.begin() + by };
    setActiveItem(items[size_t((to % size + size) % size)]);
}

void MMenuView::setCheckGutter(bool enabled) noexcept
{
    if (m_checkGutter == enabled)
        return;

    m_checkGutter = enabled;
    refresh();
}

void MMenuView::setActiveItem(MMenuItem *item) noexcept
{
    // The item being activated keeps the selection while it blinks.
    if (m_activating)
        return;

    if (item == m_activeItem)
        return;

    if (m_activeItem)
        m_activeItem->setHover(false);

    m_activeItem.reset(item);

    if (m_activeItem && m_activeItem->enabled())
    {
        m_activeItem->setHover(true);
        selectionOutline.setOpacity(1.f);
        selectionOutline.insertBefore(m_activeItem);

        // Its layout's: the menu may not have been shown yet (selected with the keyboard)
        const SkScalar height { m_activeItem->layout().calculatedHeight() };
        selectionOutline.layout().setHeight(height > 0.f ? height : SkScalar(m_activeItem->worldRect().height()));
        // Inside the view's padding, as wide as the items
        selectionOutline.layout().setPosition(YGEdgeLeft, layout().calculatedPadding(YGEdgeLeft));
        selectionOutline.layout().setPosition(YGEdgeRight, layout().calculatedPadding(YGEdgeRight));
        selectionOutline.layout().setPosition(YGEdgeTop, m_activeItem->layout().calculatedTop());
    }
    else
        selectionOutline.setParent(nullptr);

    onActiveItemChanged.notify(m_activeItem);
}

void MMenuView::clearSelection() noexcept
{
    m_selectionSerial++;

    const bool activating { m_activating };
    m_activating = false;
    setActiveItem(nullptr);
    m_activating = activating;

    selectionOutline.setParent(nullptr);
    selectionOutline.setOpacity(1.f);

    // Any lit some other way (e.g. by a blink)
    for (AKNode *child : children())
        if (auto *item { dynamic_cast<MMenuItem*>(child) })
            item->setHover(false);
}

void MMenuView::setOutlinePressed(bool pressed) noexcept
{
    selectionOutline.setOpacity(pressed ? 0.8f : 1.f);
}

void MMenuView::pointerLeaveEvent(const CZPointerLeaveEvent &event)
{
    AKContainer::pointerLeaveEvent(event);

    if (!m_clearsOnLeave)
        return;

    // Left for its submenu (see MMenu::addMenu()): the item stays selected while it's shown
    // (and if tapped, until it is)
    if (m_activeItem && m_activeItem->submenu() && (event.touchId || m_activeItem->submenu()->mapped()))
        return;

    setActiveItem(nullptr);
}

void MMenuView::activate(MMenuItem *item) noexcept
{
    if (m_activating || !item)
        return;

    m_activating = true;

    // The highlight blinks once like macOS: off, on again and shown for a moment, then the click
    // (which usually closes the menu: the last step must be drawn first, so it's a step of its own)
    static constexpr UInt32 StepMs { 70 };
    static constexpr int Steps { 3 };

    for (int i = 1; i <= Steps; i++)
    {
        CZTimer::OneShot(StepMs * i, [view = CZWeak<MMenuView>(this), weakItem = CZWeak<MMenuItem>(item), on = i != 1, last = i == Steps, serial = m_selectionSerial](CZTimer *) {
            if (!view)
                return;

            if (last)
                view->m_activating = false;

            if (!weakItem)
                return;

            // Not if the selection was cleared meanwhile (e.g. its menu was hidden)
            if (serial == view->m_selectionSerial)
            {
                view->selectionOutline.setOpacity(on ? 1.f : 0.f);
                weakItem->setHover(on);
            }

            if (!last)
                return;

            if (weakItem->onClicked)
                weakItem->onClicked();

            // The callback may have destroyed the view or the item (e.g. by closing the menu).
            if (view && weakItem)
                view->onItemActivated.notify(weakItem.get());
        });
    }
}
