#include <CZ/Marco/Roles/MPopover.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/Nodes/AKScroll.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>

using namespace CZ;

MPopover::MPopover() noexcept : MPopup()
{
    // Transparent: the background view shows the blur (or its fallback color)
    setBlurMaterial(MBlurMaterial::Popover);
    setColor(CZAdaptiveColor(0));
    setDecorations(std::make_unique<MShadowDecorations>());
    setBorderRadius(CZBorderRadius::Make(10));

    // The blur behind everything, the content sizing the popover
    m_vibrancy.setPassive();
    m_vibrancy.setDisabledColor(AKTheme::WindowBackground);
    m_vibrancy.layout().setPositionType(YGPositionTypeAbsolute);
    m_vibrancy.layout().setPosition(YGEdgeLeft, 0.f);
    m_vibrancy.layout().setPosition(YGEdgeTop, 0.f);
    m_vibrancy.layout().setWidthPercent(100.f);
    m_vibrancy.layout().setHeightPercent(100.f);
    m_vibrancy.insertBefore(&content); // Made after it: moved under it

    content.layout().setPadding(YGEdgeAll, Padding);
    content.layout().setGap(YGGutterRow, 8.f);
    setSlot(&content);
}

void MPopover::popup(const AKNode &anchor, const CZInputEvent *grab) noexcept
{
    MSurface *parent { anchor.scene() ? anchor.scene()->window() : nullptr };

    // Clicked again while open: the click's press closed it
    if (!parent || MPopup::Imp::ClickClosed(anchor, grab))
        return;

    MPopup::imp()->anchorNode.reset(const_cast<AKNode*>(&anchor));

    setMapped(false);
    setParent(parent);

    // In the parent's central node coordinates
    SkIRect rect { anchor.worldRect() };
    rect.offset(-parent->worldRect().x(), -parent->worldRect().y());
    setAnchorRect(rect);
    setAnchor(Anchor::Bottom);
    setGravity(Gravity::Bottom);
    setConstraintAdjustment(SlideX | SlideY | FlipY);
    setOffset(SkIPoint::Make(0, 6));
    setGrab(grab);
    setMapped(true);
}

void MPopover::popupBeside(MSurface &parent, const SkIRect &rect, bool right, bool grab) noexcept
{
    setMapped(false);
    imp()->anchorNode.reset();
    setParent(&parent);
    setAnchorRect(rect);
    setAnchor(right ? Anchor::Right : Anchor::Left);
    setGravity(right ? Gravity::Right : Gravity::Left);
    setConstraintAdjustment(SlideY | FlipX | SlideX | ResizeY); // Shorter if it doesn't fit (see setFittedScroll())
    setOffset(SkIPoint::Make(right ? 6 : -6, 0));
    setGrab(grab && AKApp::Get() ? &AKApp::Get()->latestInput() : nullptr);
    setMapped(true);
}

void MPopover::setFittedScroll(AKScroll *scroll) noexcept
{
    m_scroll = scroll;

    if (!m_scroll)
        return;

    m_scroll->layout().setFlexGrow(0.f);
    m_scroll->layout().setFlexShrink(1.f);
    m_scroll->layout().setMinHeight(0.f);
}

void MPopover::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
{
    MPopup::keyboardKeyEvent(e);

    if (e.isPressed && e.code == KEY_ESC)
        setMapped(false);
}

void MPopover::onUpdate() noexcept
{
    // The scroll view doesn't take its content's size by itself: it's given its height (laid out
    // first, as it is now)
    if (m_scroll && m_scroll->slot() && !m_scroll->slot()->children().empty())
    {
        scene().root()->layout().calculate();
        const SkScalar height { m_scroll->slot()->children().front()->layout().calculatedHeight() };

        if (m_scroll->layout().height().unit != YGUnitPoint || m_scroll->layout().height().value != height)
            m_scroll->layout().setHeight(height);
    }

    // Like MMenu: what the content needs now, compared with the last time (not with the assigned
    // size, which the compositor may have made smaller: asking again for it would loop)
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
