#ifndef CZ_MCOLORWELL_H
#define CZ_MCOLORWELL_H

#include <CZ/Marco/Marco.h>
#include <CZ/AK/Nodes/AKCanvas.h>
#include <CZ/Core/CZSignal.h>
#include <CZ/skia/core/SkColor.h>

/**
 * @brief A color to change (like macOS's color well): a click shows the Colors window
 *        (MColorPanel) for it.
 *
 * While the window's colors go to it, it's ringed. Its color isn't opaque: the opaque color at the
 * left, as it is at the right.
 */
class CZ::MColorWell : public AKCanvas
{
public:
    static constexpr SkScalar Width { 44.f };
    static constexpr SkScalar Height { 24.f };

    MColorWell(const SkColor4f &color = SkColors::kBlack, AKNode *parent = nullptr) noexcept;
    ~MColorWell() noexcept;

    /// Sets the color, without emitting onColorChanged (also the window's, while it's for this one).
    void setColor(const SkColor4f &color) noexcept;
    const SkColor4f &color() const noexcept { return m_color; }

    /// Whether the opacity can be chosen (true by default).
    void setShowsAlpha(bool showsAlpha) noexcept { m_showsAlpha = showsAlpha; }
    bool showsAlpha() const noexcept { return m_showsAlpha; }

    /// The Colors window is shown for it (as clicking it does).
    void activate() noexcept;

    /// The Colors window's colors go to it.
    bool active() const noexcept;

    /// The user chose a color (several times per drag in the Colors window).
    CZSignal<const SkColor4f&> onColorChanged;

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override;
    void pointerButtonEvent(const CZPointerButtonEvent &e) override;

private:
    SkColor4f m_color;
    bool m_showsAlpha { true };
};

#endif // CZ_MCOLORWELL_H
