#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/Events/AKRenderEvent.h>
#include <CZ/Core/Events/CZLayoutEvent.h>
#include <CZ/Ream/RImage.h>
#include <CZ/Ream/RPainter.h>
#include <CZ/Ream/RPass.h>

using namespace CZ;

MShadowDecorations::MShadowDecorations() noexcept :
    MDecorations(),
    m_shadow(this)
{
    m_shadow.setParent(this);
    invisibleRegion.setRect(AK_IRECT_INF);
}

void MShadowDecorations::setRadius(Int32 radius) noexcept
{
    radius = std::max(0, radius);

    if (m_radius == radius)
        return;

    m_radius = radius;
    updateMargins();
}

void MShadowDecorations::setOffset(const SkIPoint &offset) noexcept
{
    if (m_offset == offset)
        return;

    m_offset = offset;
    updateMargins();
}

void MShadowDecorations::setReservedMargins(const SkIRect &margins) noexcept
{
    if (m_reserved == margins)
        return;

    m_reserved = margins;
    updateMargins();
}

SkIRect MShadowDecorations::shadowMargins() const noexcept
{
    // A positive offset shifts the shadow towards that edge, leaving less room on the opposite side
    return {
        std::max(0, m_radius - m_offset.x()),  // L
        std::max(0, m_radius - m_offset.y()),  // T
        std::max(0, m_radius + m_offset.x()),  // R
        std::max(0, m_radius + m_offset.y())   // B
    };
}

void MShadowDecorations::onBind() noexcept
{
    MDecorations::onBind();

    // The shadow must match the surface's rounded corners; rebuild it when they change.
    surface()->onBorderRadiusChanged.subscribe(this, [this](){ m_shadow.rebuild(); });

    updateMargins();
}

void MShadowDecorations::updateMargins() noexcept
{
    // Margins are derived purely from the radius, the offset and what's reserved (no activation check)
    const SkIRect shadow { shadowMargins() };
    const SkIRect m {
        std::max(shadow.fLeft,   m_reserved.fLeft),
        std::max(shadow.fTop,    m_reserved.fTop),
        std::max(shadow.fRight,  m_reserved.fRight),
        std::max(shadow.fBottom, m_reserved.fBottom)
    };

    setMargins(m);

    // The shadow stays around the content
    m_shadow.layout().setPosition(YGEdgeLeft,   m.fLeft   - shadow.fLeft);
    m_shadow.layout().setPosition(YGEdgeTop,    m.fTop    - shadow.fTop);
    m_shadow.layout().setPosition(YGEdgeRight,  m.fRight  - shadow.fRight);
    m_shadow.layout().setPosition(YGEdgeBottom, m.fBottom - shadow.fBottom);

    // An offset-only change keeps the total margins (and thus the surface size) unchanged, so no
    // layout event would fire; rebuild the shadow image here so the new offset takes effect.
    m_shadow.rebuild();
}

void MShadowDecorations::updateInvisibleRegion() noexcept
{
    if (!surface())
        return;

    const SkIRect m { shadowMargins() };
    const Int32 w { Int32(m_shadow.layout().calculatedWidth()) };
    const Int32 h { Int32(m_shadow.layout().calculatedHeight()) };

    const CZBorderRadius &br { surface()->borderRadius() };
    const Int32 rTL { std::max(0, br.fTL) };
    const Int32 rTR { std::max(0, br.fTR) };
    const Int32 rBR { std::max(0, br.fBR) };
    const Int32 rBL { std::max(0, br.fBL) };

    // The central widget is opaque and fully covers the shadow behind it, except at its rounded
    // corners. Mark that area (the central rect minus the per-corner squares) as invisible so the
    // shadow is not composited there.
    const SkIRect central { SkIRect::MakeLTRB(m.fLeft, m.fTop, w - m.fRight, h - m.fBottom) };

    SkRegion invisible;

    if (!central.isEmpty())
    {
        invisible.setRect(central);
        invisible.op(SkIRect::MakeXYWH(central.fLeft,        central.fTop,          rTL, rTL), SkRegion::kDifference_Op);
        invisible.op(SkIRect::MakeXYWH(central.fRight - rTR, central.fTop,          rTR, rTR), SkRegion::kDifference_Op);
        invisible.op(SkIRect::MakeXYWH(central.fRight - rBR, central.fBottom - rBR, rBR, rBR), SkRegion::kDifference_Op);
        invisible.op(SkIRect::MakeXYWH(central.fLeft,        central.fBottom - rBL, rBL, rBL), SkRegion::kDifference_Op);
    }

    m_shadow.invisibleRegion = invisible;
}

/* --------------------------------- ShadowNode --------------------------------- */

MShadowDecorations::ShadowNode::ShadowNode(MShadowDecorations *deco) noexcept :
    AKRenderable(RenderableHint::Image),
    m_deco(deco)
{
    setPassive();
    layout().setPositionType(YGPositionTypeAbsolute);
    layout().setPosition(YGEdgeAll, 0.f);
    invisibleRegion.setRect(AK_IRECT_INF);
}

void MShadowDecorations::ShadowNode::rebuild() noexcept
{
    // Built in onSceneBegin(), once laid out: the layout may be stale now, e.g. the decorations were
    // just shown again after a fullscreen period (a hidden node measures 0x0), and back at the size
    // they had before they wouldn't get a layoutEvent() to fix it
    m_dirty = true;
    addDamage(AK_IRECT_INF);
}

void MShadowDecorations::ShadowNode::onSceneBegin()
{
    if (!m_dirty || !m_deco->surface())
        return;

    auto app { MApp::Get() };
    const SkIRect m { m_deco->shadowMargins() };

    const SkISize inner {
        Int32(layout().calculatedWidth()  - m.fLeft - m.fRight),
        Int32(layout().calculatedHeight() - m.fTop  - m.fBottom) };

    // Not laid out yet
    if (inner.isEmpty())
        return;

    m_dirty = false;
    m_image = app->theme()->csdShadow(scale(), inner, m_deco->m_radius, m_deco->m_offset.x(), m_deco->m_offset.y(), m_deco->surface()->borderRadius(), m_clampSides);

    m_deco->updateInvisibleRegion();
    addDamage(AK_IRECT_INF);
}

void MShadowDecorations::ShadowNode::layoutEvent(const CZLayoutEvent &e)
{
    if (!e.changes.has(CZLayoutChangeSize | CZLayoutChangeScale))
        return;

    rebuild();
}

void MShadowDecorations::ShadowNode::renderEvent(const AKRenderEvent &e)
{
    if (!m_deco->surface() || !m_image || e.damage.isEmpty())
        return;

    const SkIRect m { m_deco->shadowMargins() };
    const Int32 rad { m_deco->m_radius };

    const CZBorderRadius &br { m_deco->surface()->borderRadius() };
    const Int32 rTL { std::max(0, br.fTL) };
    const Int32 rTR { std::max(0, br.fTR) };
    const Int32 rBR { std::max(0, br.fBR) };
    const Int32 rBL { std::max(0, br.fBL) };

    // Per-side corner extent (a side's 9-slice column/row must fit both of its corners).
    const Int32 maxL { std::max(rTL, rBL) };
    const Int32 maxR { std::max(rTR, rBR) };
    const Int32 maxT { std::max(rTL, rTR) };
    const Int32 maxB { std::max(rBL, rBR) };

    const Int32 w { e.rect.width() };
    const Int32 h { e.rect.height() };

    // Skip the interior fully covered by the opaque content (perf only: the image centre is
    // transparent, so painting there is harmless but wasteful). Insetting by the largest corner
    // keeps the shadow's rounded corners intact.
    SkRegion maskedDamage { e.damage };
    SkIRect center { SkIRect::MakeLTRB(m.fLeft, m.fTop, w - m.fRight, h - m.fBottom) };
    center.inset(std::max({ maxL, maxR, maxT, maxB }) + 1, std::max({ maxL, maxR, maxT, maxB }) + 1);
    if (!center.isEmpty())
        maskedDamage.op(center.makeOffset(e.rect.topLeft()), SkRegion::Op::kDifference_Op);

    if (maskedDamage.isEmpty())
        return;

    auto *p { e.pass->getPainter() };

    RDrawImageInfo info {};
    info.image = m_image;
    info.srcScale = scale();
    info.srcTransform = CZTransform::Normal;

    auto blit = [&](const SkIRect &dst, const SkIRect &src)
    {
        if (dst.isEmpty() || src.isEmpty())
            return;
        info.dst = dst.makeOffset(e.rect.topLeft());
        info.src = SkRect::Make(src);
        p->drawImage(info, &maskedDamage);
    };

    if (m_clampSides.get() == 0)
    {
        // Not clamped: the image is the shadow at its real size; blit it 1:1 over the node.
        blit(SkIRect::MakeWH(w, h), SkIRect::MakeWH(w, h));
        return;
    }

    // Clamped: 9-slice the minimal image. Corner extents cover the shadow margin, the side's largest
    // rounded corner and the blur transition (~radius) so the stretched 1px middle strip is sampled
    // from the fully-developed straight edge (matching MTheme::csdShadow's minClamp).
    const Int32 cLW { m.fLeft   + maxL + rad };
    const Int32 cRW { m.fRight  + maxR + rad };
    const Int32 cTH { m.fTop    + maxT + rad };
    const Int32 cBH { m.fBottom + maxB + rad };

    const Int32 imgW { cLW + 1 + cRW }; // == minimal image logical width
    const Int32 imgH { cTH + 1 + cBH };

    const Int32 midW { w - cLW - cRW }; // stretched horizontally
    const Int32 midH { h - cTH - cBH }; // stretched vertically

    /* Corners */
    blit(SkIRect::MakeXYWH(0,       0,       cLW, cTH), SkIRect::MakeXYWH(0,          0,          cLW, cTH)); // TL
    blit(SkIRect::MakeXYWH(w - cRW, 0,       cRW, cTH), SkIRect::MakeXYWH(imgW - cRW, 0,          cRW, cTH)); // TR
    blit(SkIRect::MakeXYWH(0,       h - cBH, cLW, cBH), SkIRect::MakeXYWH(0,          imgH - cBH, cLW, cBH)); // BL
    blit(SkIRect::MakeXYWH(w - cRW, h - cBH, cRW, cBH), SkIRect::MakeXYWH(imgW - cRW, imgH - cBH, cRW, cBH)); // BR

    /* Edges */
    if (midW > 0)
    {
        blit(SkIRect::MakeXYWH(cLW, 0,       midW, cTH), SkIRect::MakeXYWH(cLW, 0,          1, cTH)); // Top
        blit(SkIRect::MakeXYWH(cLW, h - cBH, midW, cBH), SkIRect::MakeXYWH(cLW, imgH - cBH, 1, cBH)); // Bottom
    }
    if (midH > 0)
    {
        blit(SkIRect::MakeXYWH(0,       cTH, cLW, midH), SkIRect::MakeXYWH(0,          cTH, cLW, 1)); // Left
        blit(SkIRect::MakeXYWH(w - cRW, cTH, cRW, midH), SkIRect::MakeXYWH(imgW - cRW, cTH, cRW, 1)); // Right
    }
}
