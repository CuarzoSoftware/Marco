#ifndef MFLYINGSURFACE_H
#define MFLYINGSURFACE_H

#include <CZ/Marco/Roles/MSubsurface.h>
#include <CZ/skia/core/SkRect.h>
#include <functional>

/**
 * @brief Something that moves over a surface and past its edges, for a moment: an icon flying to
 *        where it was dropped, growing as it opens, bouncing…
 *
 * A subsurface (so its parent doesn't clip it, and moving it doesn't redraw the parent), transparent
 * and click-through. Add what it shows as a child, sized to it (100 %), then move it with setRect(),
 * usually from a CZAnimation. When it lands call finish().
 *
 * Like any subsurface it isn't shown until it's mapped, see setMapped().
 */
class CZ::MFlyingSurface : public MSubsurface
{
public:
    /** @param parent The surface it moves over. It's placed above it and its other subsurfaces. */
    MFlyingSurface(MSurface *parent = nullptr) noexcept;

    /**
     * @brief Moves and resizes it, rounded to whole points (at least 1 x 1).
     *
     * Relative to coordinatesOrigin(), see MSubsurface::setPos().
     */
    void setRect(const SkRect &rect) noexcept;

    /** @brief It landed: unmaps it and calls onFinished. Does nothing if it already finished. */
    void finish() noexcept;

    /** @brief Whether finish() was called. */
    bool finished() const noexcept { return m_finished; }

    /**
     * @brief Called after finish(), from a later event loop iteration: it can be destroyed there.
     *
     * Not called if it's destroyed before.
     */
    std::function<void()> onFinished;

private:
    bool m_finished { false };
};

#endif // MFLYINGSURFACE_H
