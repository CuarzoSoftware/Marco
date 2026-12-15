#include <CZ/Marco/Roles/MPopover.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/AK/AKScene.h>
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
    const SkRegion empty;
    m_vibrancy.setInputRegion(&empty);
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

    if (!parent)
        return;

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

void MPopover::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
{
    MPopup::keyboardKeyEvent(e);

    if (e.isPressed && e.code == KEY_ESC)
        setMapped(false);
}

void MPopover::onUpdate() noexcept
{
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
