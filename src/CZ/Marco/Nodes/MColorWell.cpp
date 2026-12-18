#include <CZ/Marco/Nodes/MColorWell.h>
#include <CZ/Marco/Roles/MColorPanel.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <CZ/skia/core/SkCanvas.h>
#include <CZ/skia/core/SkRRect.h>
#include <linux/input-event-codes.h>

using namespace CZ;

MColorWell::MColorWell(const SkColor4f &color, AKNode *parent) noexcept : AKCanvas(parent), m_color(color)
{
    layout().setWidth(Width);
    layout().setHeight(Height);
    layout().setFlexShrink(0.f);

    // Ringed while it's the window's (or not anymore)
    MColorPanel::Get().onColorChanged.subscribe(this, [this](const SkColor4f &){ redraw(); });
    MColorPanel::Get().onMappedChanged.subscribe(this, [this]{ redraw(); });
}

MColorWell::~MColorWell() noexcept
{
    MColorPanel::Get().release(this);
}

void MColorWell::setColor(const SkColor4f &color) noexcept
{
    if (color == m_color)
        return;

    m_color = color;

    if (active())
        MColorPanel::Get().setColor(color);

    redraw();
}

void MColorWell::activate() noexcept
{
    MColorPanel::Get().show(this, m_color, [this](const SkColor4f &color){
        m_color = color;
        redraw();
        onColorChanged.notify(color);
    }, m_showsAlpha, MColorPanel::WindowOf(*this));
    redraw();
}

bool MColorWell::active() const noexcept
{
    return MColorPanel::Get().targets(this) && MColorPanel::Get().mapped();
}

void MColorWell::draw(SkCanvas &canvas, const SkSize &size)
{
    canvas.clear(SK_ColorTRANSPARENT);
    const bool on { active() };
    const SkRect outer { SkRect::MakeWH(size.width(), size.height()).makeInset(0.5f, 0.5f) };
    SkPaint paint;
    paint.setAntiAlias(true);

    // A bezel, the color inside
    paint.setColor(AKTheme::ControlFill.resolve(colorScheme()));
    canvas.drawRRect(SkRRect::MakeRectXY(outer, 5.f, 5.f), paint);
    paint.setStyle(SkPaint::kStroke_Style);
    paint.setColor(on ? AKTheme::ControlAccent.resolve(colorScheme()) : SkColor(0x33000000));
    paint.setStrokeWidth(on ? 2.f : 1.f);
    canvas.drawRRect(SkRRect::MakeRectXY(on ? outer.makeInset(0.5f, 0.5f) : outer, 5.f, 5.f), paint);

    const SkRect inner { outer.makeInset(4.f, 4.f) };
    const SkRRect rr { SkRRect::MakeRectXY(inner, 2.f, 2.f) };
    canvas.save();
    canvas.clipRRect(rr, true);
    paint.setStyle(SkPaint::kFill_Style);
    paint.setColor4f({ m_color.fR, m_color.fG, m_color.fB, 1.f });
    canvas.drawRect(inner, paint);

    if (m_color.fA < 1.f)
    {
        const SkRect half { SkRect::MakeLTRB(inner.centerX(), inner.top(), inner.right(), inner.bottom()) };
        SkPaint light, dark;
        light.setColor(SK_ColorWHITE);
        dark.setColor(0xFFCCCCCC);
        canvas.drawRect(half, light);

        for (SkScalar y = half.top(); y < half.bottom(); y += 4.f)
            for (SkScalar x = half.left() + (int((y - half.top()) / 4.f) % 2 ? 4.f : 0.f); x < half.right(); x += 8.f)
                canvas.drawRect(SkRect::MakeLTRB(x, y, std::min(x + 4.f, half.right()), std::min(y + 4.f, half.bottom())), dark);

        paint.setColor4f(m_color);
        canvas.drawRect(half, paint);
    }

    canvas.restore();
    paint.setStyle(SkPaint::kStroke_Style);
    paint.setStrokeWidth(1.f);
    paint.setColor(0x26000000);
    canvas.drawRRect(rr, paint);
}

void MColorWell::pointerButtonEvent(const CZPointerButtonEvent &e)
{
    AKCanvas::pointerButtonEvent(e);

    if (e.button == BTN_LEFT && !e.pressed)
        activate();
}
