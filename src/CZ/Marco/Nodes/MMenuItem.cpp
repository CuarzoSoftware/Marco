#include <CZ/Marco/Nodes/MMenuItem.h>
#include <CZ/Marco/Nodes/MMenuView.h>
#include <CZ/Marco/Nodes/MMenuDivider.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>

using namespace CZ;

MMenuItem::MMenuItem(AKNode *parent) noexcept : AKContainer(YGFlexDirectionRow, false, parent)
{
    layout().setAlignItems(YGAlignCenter);
    layout().setJustifyContent(YGJustifyFlexStart);
    layout().setGap(YGGutterAll, 8.f);
}

void MMenuItem::itemReady() noexcept
{
    auto *view { menuView() };
    applyStyle(view ? view->style() : MMenuStyle {});

    if (view)
        view->refresh();
}

void MMenuItem::applyStyle(const MMenuStyle &style) noexcept
{
    layout().setGap(YGGutterAll, style.gap * style.scale);
}

void MMenuItem::setHidden(bool hidden) noexcept
{
    if (m_hidden == hidden)
        return;

    m_hidden = hidden;

    if (!dynamic_cast<MMenuDivider*>(this)) // Their view shows those
        setVisible(!hidden);

    if (auto *view { menuView() })
        view->refresh();
}

MMenuView *MMenuItem::menuView() const noexcept
{
    return dynamic_cast<MMenuView*>(parent());
}

void MMenuItem::pointerEnterEvent(const CZPointerEnterEvent &event)
{
    AKContainer::pointerEnterEvent(event);

    if (auto *view { menuView() })
        view->setActiveItem(this);
}

void MMenuItem::pointerButtonEvent(const CZPointerButtonEvent &event)
{
    AKContainer::pointerButtonEvent(event);

    if (event.button != BTN_LEFT || !enabled())
        return;

    // It opens a submenu (on hover): nothing to activate
    if (submenu())
        return;

    auto *view { menuView() };

    if (view && view->activating())
        return;

    // Dim the selection outline while the item is held.
    if (view)
        view->setOutlinePressed(event.pressed);

    if (event.pressed || event.cancelled)
        return;

    // Blinks, then runs onClicked and notifies onItemActivated (see MMenuView::activate()).
    if (view)
    {
        view->activate(this);
        return;
    }

    if (onClicked)
        onClicked();
}
