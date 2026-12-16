#include <CZ/Marco/Roles/MFlyingSurface.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/skia/core/SkRegion.h>
#include <algorithm>
#include <cmath>

using namespace CZ;

MFlyingSurface::MFlyingSurface(MSurface *parent) noexcept : MSubsurface(parent)
{
    setColor(CZAdaptiveColor(0x00000000));

    // Clicks go to what's below
    SkRegion empty;
    setCustomInputRegion(&empty);
}

void MFlyingSurface::setRect(const SkRect &rect) noexcept
{
    layout().setWidth(std::max(1, Int32(std::lround(rect.width()))));
    layout().setHeight(std::max(1, Int32(std::lround(rect.height()))));
    setPos(Int32(std::lround(rect.x())), Int32(std::lround(rect.y())));
}

void MFlyingSurface::finish() noexcept
{
    if (m_finished)
        return;

    m_finished = true;
    setMapped(false);

    CZTimer::OneShot(0, [self = CZWeak<MFlyingSurface>(this)](CZTimer *) {
        if (!self || !self->onFinished)
            return;

        // Copied: it may destroy the surface
        const auto callback { self->onFinished };
        callback();
    });
}
