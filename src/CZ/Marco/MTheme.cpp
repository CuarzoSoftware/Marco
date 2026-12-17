#include <CZ/Marco/MTheme.h>
#include <CZ/Ream/RImage.h>

using namespace CZ;

MTheme::MTheme() noexcept : AKTheme() {}

std::shared_ptr<RImage> MTheme::csdBorderRadiusMask(Int32 scale, Int32 radius) noexcept
{
    if (radius <= 0)
        return std::shared_ptr<RImage>();

    const auto key { std::make_tuple(scale, radius) };
    auto it = m_csdBorderRadiusMask.find(key);

    if (it != m_csdBorderRadiusMask.end())
        return it->second;

    // Of the top left corner: the node rotates it to cover the other ones
    auto result { windowCornerMask(scale, radius, true, true) }; // Shared with other apps

    if (result)
        m_csdBorderRadiusMask[key] = result;

    return result;
}

std::shared_ptr<RImage> MTheme::csdShadow(Int32 scale, const SkISize &innerSize, Int32 radius, Int32 offsetX, Int32 offsetY, const CZBorderRadius &corners, CZ::CZBitset<ShadowClamp> &sides) noexcept
{
    if (innerSize.isEmpty() || radius <= 0)
    {
        sides.set(0);
        return std::shared_ptr<RImage>();
    }

    WindowShadow shadow;
    shadow.radius = radius;
    shadow.offset = { offsetX, offsetY };
    shadow.corners = corners;
    shadow.highlight = true;

    // Smallest content that still yields a correct 9-slice. Must match the renderer's corner extents
    // (see MShadowDecorations).
    const SkISize minClamp { shadow.minSize() };
    const auto key { std::make_tuple(scale, radius, offsetX, offsetY, corners.fTL, corners.fTR, corners.fBR, corners.fBL) };

    SkISize content { innerSize };

    if (content.width() < minClamp.width() || content.height() < minClamp.height())
        sides.set(0); // too small to clamp: render the shadow at its real size
    else
    {
        sides.set(ShadowClampX | ShadowClampY);

        auto it = m_csdShadow.find(key);

        if (it != m_csdShadow.end())
            return it->second;

        content = minClamp; // minimal representative image; the renderer stretches the middle
    }

    // The standard one (stretched) is shared with other apps, one for a window's size is drawn here
    auto result { sides.get() != 0 ? windowShadow(scale, content, shadow) : MakeWindowShadow(scale, content, shadow) };

    if (result && sides.get() != 0)
        m_csdShadow[key] = result;

    return result;
}
