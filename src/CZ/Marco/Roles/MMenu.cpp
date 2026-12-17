#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Private/MMenuPrivate.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/Marco/Nodes/MMenuDivider.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Core/CZTime.h>
#include <CZ/Core/Events/CZPointerScrollEvent.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>
#include <algorithm>

using namespace CZ;

MMenu::MMenu() noexcept : MPopup()
{
    setBlurMaterial(MBlurMaterial::Menu);
    setColor(CZAdaptiveColor(0));
    setDecorations(std::make_unique<MShadowDecorations>());
    setBorderRadius(CZBorderRadius::Make(8));

    // The blur behind everything, the items (the slot) sizing the menu
    m_vibrancy.setPassive();
    m_vibrancy.layout().setPositionType(YGPositionTypeAbsolute);
    m_vibrancy.layout().setPosition(YGEdgeLeft, 0.f);
    m_vibrancy.layout().setPosition(YGEdgeTop, 0.f);
    m_vibrancy.layout().setWidthPercent(100.f);
    m_vibrancy.layout().setHeightPercent(100.f);

    view.layout().setPadding(YGEdgeAll, Padding);
    view.setCheckGutter(true);

    // The items inside a clip: scrolled when the menu gets less height than they need
    view.setParent(&m_clip);
    view.layout().setFlexShrink(0.f); // Always their whole height (the clip shrinks instead)
    m_clip.layout().setFlexShrink(1.f);
    m_clip.layout().setMinHeight(0.f);
    setSlot(&view);

    m_upArrow.onHoverChanged = [this](bool hover){
        m_scrollDirection = hover ? -1 : (m_scrollDirection == -1 ? 0 : m_scrollDirection);
        scrollTick();
    };

    m_downArrow.onHoverChanged = [this](bool hover){
        m_scrollDirection = hover ? 1 : (m_scrollDirection == 1 ? 0 : m_scrollDirection);
        scrollTick();
    };

    // Opened again from the top
    onMappedChanged.subscribe(this, [this]{
        if (!mapped())
        {
            m_scrollDirection = 0;
            setScrollOffset(0.f);
        }
    });

    view.onItemActivated.subscribe(this, [this](MMenuItem*){ dismiss(); });
    view.onActiveItemChanged.subscribe(this, [this](MMenuItem *item){ activeItemChanged(item); });

    // For the keys (see keyboardKeyEvent())
    setKeyboardFocusable(true);

    onMappedChanged.subscribe(this, [this]{
        if (mapped())
            return setKeyboardFocus(true);

        // Closed: nothing is selected the next time, and its submenus close too
        content().setActiveItem(nullptr);
        showSubmenu(nullptr);
    });
}

MMenuView &MMenu::content() noexcept
{
    return hasContent() ? *m_content : view;
}

bool MMenu::hasContent() const noexcept
{
    // Not if another menu took it since
    return m_content && m_content->parent() == &view;
}

void MMenu::setContent(MMenuView *content) noexcept
{
    const bool here { hasContent() };

    if (m_content.get() == content && (!content || here))
        return;

    if (m_content)
    {
        if (here)
            m_content->setActiveItem(nullptr);

        delete m_contentActivated;
        delete m_contentActive;

        if (here)
            m_content->setParent(nullptr);
    }

    m_content.reset(content);

    if (!content)
        return;

    content->setParent(&view);
    content->refresh();
    m_contentActivated = content->onItemActivated.subscribe(this, [this](MMenuItem*){
        if (hasContent())
            dismiss();
    });
    m_contentActive = content->onActiveItemChanged.subscribe(this, [this](MMenuItem *item){
        if (hasContent())
            activeItemChanged(item);
    });
}

void MMenu::selectFirst() noexcept
{
    content().setActiveItem(nullptr);
    content().moveActiveItem(1);

    if (MMenuItem *item { content().activeItem() })
        scrollToShow(*item);
}

void MMenu::activeItemChanged(MMenuItem *item) noexcept
{
    // The hovered item's is shown (see addMenu())
    showSubmenu(item);
}

bool MMenu::hasSubmenu(const MMenuItem &item) const noexcept
{
    return item.submenu() != nullptr;
}

MMenu *MMenu::shownSubmenu() const noexcept
{
    for (const auto &menu : m_submenus)
        if (menu->mapped())
            return menu.get();

    return nullptr;
}

void MMenu::enterSubmenu(MMenuItem &item) noexcept
{
    showSubmenu(&item);

    if (item.submenu())
        item.submenu()->selectFirst();
}

void MMenu::leaveSubmenu() noexcept
{
    showSubmenu(nullptr);
}

void MMenu::moveOut(int direction, const CZKeyboardKeyEvent &event) noexcept
{
    CZ_UNUSED(direction)
    CZ_UNUSED(event)
}

void MMenu::dismiss() noexcept
{
    // The first one is closed: the others with it
    if (m_parentMenu)
        m_parentMenu->dismiss();
    else
        setMapped(false);
}

void MMenu::keyboardKeyEvent(const CZKeyboardKeyEvent &event)
{
    MPopup::keyboardKeyEvent(event);
    handleKey(event);
}

bool MMenu::handleKey(const CZKeyboardKeyEvent &event) noexcept
{
    if (!event.isPressed || content().activating())
        return false;

    // Submenus get the keys through the first menu, the one with the grab
    MMenu *parentMenu { nullptr }, *menu { this };

    for (MMenu *next; (next = menu->shownSubmenu()) && next->content().activeItem(); menu = next)
        parentMenu = menu;

    MMenuView &rows { menu->content() };

    if (rows.activating())
        return false;

    MMenuItem *item { rows.activeItem() };
    const bool submenu { item && item->enabled() && menu->hasSubmenu(*item) };
    const auto move { [menu, &rows](int by){
        rows.moveActiveItem(by);

        if (MMenuItem *item { rows.activeItem() })
            menu->scrollToShow(*item);
    } };

    switch (event.code)
    {
    case KEY_DOWN: move(1); break;
    case KEY_UP:   move(-1); break;
    case KEY_HOME: menu->selectFirst(); break;
    case KEY_END:
        rows.setActiveItem(nullptr);
        move(-1);
        break;
    case KEY_RIGHT:
        submenu ? menu->enterSubmenu(*item) : moveOut(1, event);
        break;
    case KEY_LEFT:
        parentMenu ? parentMenu->leaveSubmenu() : moveOut(-1, event);
        break;
    case KEY_ENTER:
    case KEY_KPENTER:
    case KEY_SPACE:
        if (submenu)
            menu->enterSubmenu(*item);
        else if (item && item->enabled())
            rows.activate(item);
        break;
    case KEY_ESC:
        parentMenu ? parentMenu->leaveSubmenu() : dismiss();
        break;
    default:
        return false;
    }

    return true;
}

void MMenu::showSubmenu(MMenuItem *item) noexcept
{
    MMenu *shown { item && item->enabled() && mapped() ? item->submenu() : nullptr };

    for (auto &menu : m_submenus)
        if (menu.get() != shown && menu->mapped())
            menu->setMapped(false);

    if (!shown || shown->mapped())
        return;

    shown->setMapped(false);
    shown->setParent(this);
    shown->layout().setWidthAuto();
    shown->layout().setHeightAuto();

    // At the item's right, the submenu's first item level with it (its padding above it)
    SkIRect rect { item->worldRect() };
    rect.offset(-worldRect().x(), -worldRect().y());
    shown->setAnchorRect(rect);
    shown->setAnchor(Anchor::TopRight);
    shown->setGravity(Gravity::BottomRight);
    shown->setConstraintAdjustment(SlideY | FlipX | ResizeY);
    shown->setOffset(Padding, -Padding);
    shown->setGrab(nullptr);
    shown->setMapped(true);
}

void MMenu::onUpdate() noexcept
{
    // Shown with the size the compositor assigned (fixed since then, see assignedRectChanged()):
    // if its items change meanwhile (e.g. an app fills its menu once it's told it's shown), it
    // asks for the size they need now. MPopup then has it positioned again (and scrolls if the
    // compositor gives it less).
    if (mapped())
    {
        const SkISize content { minContentSize() };

        if (m_contentSize.width() >= 0 && content != m_contentSize)
        {
            layout().setWidth(content.width());
            layout().setHeight(content.height());
        }

        m_contentSize = content;
    }
    else
        m_contentSize = { -1, -1 };

    MPopup::onUpdate();
}

void MMenu::assignedRectChanged()
{
    MPopup::assignedRectChanged();
    setScrollOffset(m_scrollOffset);
}

void MMenu::setScrollOffset(SkScalar offset) noexcept
{
    const SkScalar arrow { SkScalar(ScrollArrowHeight) };

    // The items' whole height vs the height the compositor gave it
    scene().root()->layout().calculate();
    const SkScalar content { view.layout().calculatedHeight() };
    const SkScalar height { SkScalar(assignedRect().height()) };
    const bool scrolls { height > 0.f && content > height + 0.5f };

    // Scrolled to the end: the top arrow shown, the bottom one hidden
    const SkScalar maxOffset { scrolls ? content - (height - arrow) : 0.f };
    m_scrollOffset = std::clamp(offset, 0.f, std::max(0.f, maxOffset));

    const bool up { scrolls && m_scrollOffset > 0.5f };
    const bool down { scrolls && m_scrollOffset < maxOffset - 0.5f };
    m_upArrow.setVisible(up);
    m_downArrow.setVisible(down);
    m_clip.layout().setMargin(YGEdgeTop, up ? arrow : 0.f);
    m_clip.layout().setMargin(YGEdgeBottom, down ? arrow : 0.f);
    view.layout().setPosition(YGEdgeTop, -m_scrollOffset);

    // Nothing more that way: stop
    if ((m_scrollDirection < 0 && !up) || (m_scrollDirection > 0 && !down))
        m_scrollDirection = 0;

    update();
}

void MMenu::scrollToShow(const AKNode &node) noexcept
{
    if (!m_upArrow.visible() && !m_downArrow.visible())
        return;

    // Its top in view coordinates
    scene().root()->layout().calculate();
    SkScalar top { 0.f };
    const AKNode *n { &node };

    for (; n && n != &view; n = n->parent())
        top += n->layout().calculatedTop();

    if (!n)
        return;

    const SkScalar arrow { SkScalar(ScrollArrowHeight) };
    const SkScalar bottom { top + node.layout().calculatedHeight() };
    const SkScalar visible { SkScalar(assignedRect().height()) - 2.f * arrow }; // Both arrows: the least room

    if (top < m_scrollOffset + arrow)
        setScrollOffset(top - arrow);
    else if (bottom > m_scrollOffset + visible)
        setScrollOffset(bottom - visible);
}

void MMenu::scrollTick() noexcept
{
    if (m_scrollDirection == 0)
    {
        m_scrolling = false;

        if (m_scrollTimer)
            m_scrollTimer->stop();
        return;
    }

    const UInt64 now { CZTime::Ms() };

    if (!m_scrollTimer)
        m_scrollTimer = std::make_unique<CZTimer>([this](CZTimer*){ scrollTick(); });

    // Started now: its first step on the next tick
    if (!m_scrolling)
    {
        m_scrolling = true;
        m_lastScrollMs = now;
    }
    else
    {
        const SkScalar elapsed { SkScalar(std::min<UInt64>(now - m_lastScrollMs, 100)) / 1000.f };
        m_lastScrollMs = now;
        setScrollOffset(m_scrollOffset + m_scrollDirection * ScrollSpeed * elapsed);
    }

    if (m_scrollDirection != 0)
        m_scrollTimer->start(16);
    else
    {
        m_scrolling = false;
        m_scrollTimer->stop();
    }
}

void MMenu::pointerScrollEvent(const CZPointerScrollEvent &event)
{
    MPopup::pointerScrollEvent(event);

    if (event.hasY && (m_upArrow.visible() || m_downArrow.visible()))
        setScrollOffset(m_scrollOffset + event.axes.y());
}

/* ---------------------------------------- ScrollArrow ---------------------------------------- */

MMenu::ScrollArrow::ScrollArrow(bool up, AKNode *parent) noexcept :
    AKContainer(YGFlexDirectionRow, false, parent),
    icon(up ? "expand_less" : "expand_more", 14, this)
{
    icon.setPassive();
    layout().setPositionType(YGPositionTypeAbsolute);
    layout().setPosition(YGEdgeLeft, 0.f);
    layout().setPosition(up ? YGEdgeTop : YGEdgeBottom, 0.f);
    layout().setWidthPercent(100.f);
    layout().setHeight(ScrollArrowHeight);
    layout().setJustifyContent(YGJustifyCenter);
    layout().setAlignItems(YGAlignCenter);
    icon.setColor(AKTheme::Label);
    setVisible(false);
}

void MMenu::ScrollArrow::pointerEnterEvent(const CZPointerEnterEvent &event)
{
    AKContainer::pointerEnterEvent(event);

    if (onHoverChanged)
        onHoverChanged(true);
}

void MMenu::ScrollArrow::pointerLeaveEvent(const CZPointerLeaveEvent &event)
{
    AKContainer::pointerLeaveEvent(event);

    if (onHoverChanged)
        onHoverChanged(false);
}

MMenu::~MMenu()
{
    m_items.clear();
    m_submenus.clear();
}

MMenu::Imp *MMenu::imp() const noexcept
{
    return m_imp.get();
}

MMenuAction &MMenu::addAction(const std::string &text, std::function<void()> onClicked, bool enabled) noexcept
{
    auto action { std::make_unique<MMenuAction>(text, &view) };
    action->onClicked = std::move(onClicked);
    action->setEnabled(enabled);
    MMenuAction &ref { *action };
    m_items.emplace_back(std::move(action));
    return ref;
}

MMenu &MMenu::addMenu(const std::string &text, bool enabled) noexcept
{
    auto menu { std::make_unique<MMenu>() };
    menu->m_parentMenu.reset(this);
    addAction(text, {}, enabled).setSubmenu(menu.get());

    MMenu &ref { *menu };
    m_submenus.emplace_back(std::move(menu));
    return ref;
}

void MMenu::addDivider(const std::string &title) noexcept
{
    if (title.empty() && (m_items.empty() || dynamic_cast<MMenuDivider*>(m_items.back().get())))
        return;

    auto divider { std::make_unique<MMenuDivider>(&view) };
    divider->setTitle(title);
    m_items.push_back(std::move(divider));
}

void MMenu::clear() noexcept
{
    for (auto &menu : m_submenus)
        menu->setMapped(false);

    m_items.clear();
    m_submenus.clear();
}

void MMenu::popupAt(MSurface &parent, SkPoint pos, const CZInputEvent *grab) noexcept
{
    setMapped(false);
    MPopup::imp()->anchorNode.reset();

    if (m_items.empty())
        return;

    setParent(&parent);
    layout().setWidthAuto();
    layout().setHeightAuto();
    setAnchorRect(SkIRect::MakeXYWH(int(pos.x()) - parent.worldRect().x(), int(pos.y()) - parent.worldRect().y(), 1, 1));
    setAnchor(Anchor::BottomRight);
    setGravity(Gravity::BottomRight);
    setConstraintAdjustment(SlideX | SlideY | FlipX | FlipY | ResizeY); // Too tall: scrolls
    setOffset(0, 0);
    setGrab(grab);
    setMapped(true);
}

void MMenu::popup(const AKNode &anchor, const CZInputEvent *grab) noexcept
{
    MSurface *parent { anchor.scene() ? anchor.scene()->window() : nullptr };

    // Clicked again while open: the click's press closed it
    if (!parent || MPopup::Imp::ClickClosed(anchor, grab))
        return;

    MPopup::imp()->anchorNode.reset(const_cast<AKNode*>(&anchor));

    setMapped(false);
    setParent(parent);

    // Its whole size again (the last one may have been shrunk, see assignedRectChanged())
    layout().setWidthAuto();
    layout().setHeightAuto();

    // In the parent's central node coordinates
    SkIRect rect { anchor.worldRect() };
    rect.offset(-parent->worldRect().x(), -parent->worldRect().y());
    setAnchorRect(rect);
    setAnchor(Anchor::BottomLeft);
    setGravity(Gravity::BottomRight);
    setConstraintAdjustment(SlideX | SlideY | FlipX | FlipY | ResizeY); // Too tall: scrolls
    setOffset(0, 4);
    setGrab(grab);
    setMapped(true);
}
