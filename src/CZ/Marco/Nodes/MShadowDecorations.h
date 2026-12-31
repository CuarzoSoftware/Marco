#ifndef MSHADOWDECORATIONS_H
#define MSHADOWDECORATIONS_H

#include <CZ/Marco/Nodes/MDecorations.h>
#include <CZ/Marco/MTheme.h>
#include <CZ/skia/core/SkPoint.h>

/**
 * @brief Default client-side decorations: a drop shadow that matches the surface's rounded corners.
 *
 * The shadow is fully described by a blur radius() and an offset() (x, y). These are
 * plain, settable parameters: the node does not inspect the surface's activation state itself.
 * A role decides the look - e.g. MToplevel sets a larger radius/offset while active and a smaller
 * one while inactive, whereas MPopup leaves them fixed. The rounded-corner radii come from the
 * surface (MSurface::borderRadius()); the shadow reacts to onBorderRadiusChanged.
 *
 * The rounded content corners themselves are drawn by MSurface (DstIn masks), which composites them
 * after the content and before this shadow, so the sequence is: content -> corner masks -> shadow.
 */
class CZ::MShadowDecorations : public MDecorations
{
public:
    MShadowDecorations() noexcept;

    /** @brief Sets the shadow blur radius (in logical pixels). */
    void setRadius(Int32 radius) noexcept;

    /** @brief The shadow blur radius (in logical pixels), MTheme::CSDShadowActiveRadius by default. */
    Int32 radius() const noexcept { return m_radius; }

    /** @brief Sets the shadow offset. A positive x/y shifts the shadow right/down. */
    void setOffset(const SkIPoint &offset) noexcept;

    /** @brief The shadow offset, (0, MTheme::CSDShadowActiveOffsetY) by default. */
    const SkIPoint &offset() const noexcept { return m_offset; }

    /**
     * @brief The least margins(), even if the shadow needs less. None by default.
     *
     * With those of the largest shadow the surface will have, switching to a smaller one moves
     * neither the content nor the pointer within the surface, and keeps its size.
     */
    void setReservedMargins(const SkIRect &margins) noexcept;

    /** @brief The space the shadow needs, without what's reserved (see setReservedMargins()). */
    SkIRect shadowMargins() const noexcept;

protected:
    /// @cond INTERNAL
    // Draws the theme drop shadow.
    class ShadowNode : public AKRenderable
    {
    public:
        ShadowNode(MShadowDecorations *deco) noexcept;
        // The shadow image must be rebuilt from the node size, the decoration's radius/offset and
        // the surface's corner radii (done in onSceneBegin(), once laid out).
        void rebuild() noexcept;
    protected:
        void onSceneBegin() override;
        bool m_dirty { true };
        void layoutEvent(const CZLayoutEvent &e) override;
        void renderEvent(const AKRenderEvent &e) override;
        MShadowDecorations *m_deco;
        std::shared_ptr<RImage> m_image;
        CZBitset<MTheme::ShadowClamp> m_clampSides;
    };

    void onBind() noexcept override;
    void updateMargins() noexcept;

    // Recomputes the shadow's invisible region: the central widget area minus the rounded corners,
    // which is fully covered by the opaque content and therefore needs no shadow behind it.
    void updateInvisibleRegion() noexcept;

    SkIRect m_reserved { 0, 0, 0, 0 };
    Int32 m_radius { MTheme::CSDShadowActiveRadius };
    SkIPoint m_offset { 0, MTheme::CSDShadowActiveOffsetY };
    ShadowNode m_shadow;
    /// @endcond
};

#endif // MSHADOWDECORATIONS_H
