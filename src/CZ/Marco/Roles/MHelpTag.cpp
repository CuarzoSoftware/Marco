#include <CZ/Marco/Roles/MHelpTag.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>

using namespace CZ;

MHelpTag::MHelpTag() noexcept : MPopup(),
    m_label("", this),
    m_key("", this),
    m_timer([this](CZTimer *){ show(); })
{
    // Like the classic macOS help tags (and Logic Pro's): pale yellow, black text, a light shadow
    setBorderRadius(CZBorderRadius::Make(3));
    auto shadow { std::make_unique<MShadowDecorations>() };
    shadow->setRadius(8);
    shadow->setOffset({ 0, 2 });
    setDecorations(std::move(shadow));

    layout().setFlexDirection(YGFlexDirectionRow);
    layout().setAlignItems(YGAlignCenter);
    layout().setPadding(YGEdgeVertical, 3.f);
    layout().setPadding(YGEdgeHorizontal, 7.f);
    layout().setGap(YGGutterColumn, 8.f);

    const SkRegion empty;
    m_label.setInputRegion(&empty);
    m_key.setInputRegion(&empty);
    m_label.setFontSize(11.f);
    m_key.setFontSize(11.f);
    setColors(CZAdaptiveColor(DefaultFill, DefaultFill), CZAdaptiveColor(0xFF000000, 0xFF000000), CZAdaptiveColor(0x99000000, 0x99000000));

    // Never in the way: the pointer goes through it, and without a grab it gets no keyboard focus
    setCustomInputRegion(&empty);
    setConstraintAdjustment(SlideX | SlideY | FlipY);
}

void MHelpTag::setColors(CZAdaptiveColor fill, CZAdaptiveColor text, CZAdaptiveColor key) noexcept
{
    setColor(fill);
    m_label.setTextColor(text);
    m_key.setTextColor(key);
}

void MHelpTag::rest(const AKNode &node, const std::string &text, const std::string &shortcut) noexcept
{
    MSurface *window { node.scene() ? node.scene()->window() : nullptr };

    // A move: hidden until the pointer stays still again
    hide();

    if (!window || text.empty())
        return;

    const SkPoint p { AKApp::Get()->pointer().pos() };
    m_target = window;
    m_pos = SkIPoint::Make(Int32(p.x()) - window->worldRect().x(), Int32(p.y()) - window->worldRect().y());
    m_label.setText(text);
    m_key.setText(shortcut);
    m_key.setVisible(!shortcut.empty());
    m_timer.start(DelayMs);
}

void MHelpTag::hide() noexcept
{
    m_timer.stop();

    if (mapped())
        setMapped(false);
}

void MHelpTag::show() noexcept
{
    MSurface *window { m_target.get() };

    if (!window || !window->mapped())
        return;

    setParent(window);
    layout().setWidthAuto();
    layout().setHeightAuto();
    setAnchorRect(SkIRect::MakeXYWH(m_pos.x(), m_pos.y(), 1, 1));
    setAnchor(Anchor::TopLeft);
    setGravity(Gravity::BottomRight);
    setOffset(0, OffsetY);
    setGrab(nullptr);
    setMapped(true);
}
