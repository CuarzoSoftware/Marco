#include <CZ/Marco/Roles/MColorPanel.h>
#include <CZ/Marco/Roles/MHelpTag.h>
#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/AK/Nodes/AKCanvas.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <CZ/Core/Events/CZPointerMoveEvent.h>
#include <CZ/skia/core/SkCanvas.h>
#include <CZ/skia/core/SkRRect.h>
#include <CZ/skia/effects/SkGradientShader.h>
#include <linux/input-event-codes.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <numbers>

using namespace CZ;

static constexpr SkScalar Width { 260.f };
static constexpr SkScalar Padding { 12.f };
static constexpr size_t SavedCount { 12 };

/* ------------------------------------------- Colors ------------------------------------------- */

static void ToHSV(const SkColor4f &c, float &h, float &s, float &v) noexcept
{
    const float max { std::max({ c.fR, c.fG, c.fB }) }, min { std::min({ c.fR, c.fG, c.fB }) };
    const float d { max - min };
    v = max;
    s = max > 0.f ? d / max : 0.f;

    if (d <= 0.f)
        return; // Gray: the hue stays

    if (max == c.fR)
        h = 60.f * std::fmod((c.fG - c.fB) / d, 6.f);
    else if (max == c.fG)
        h = 60.f * ((c.fB - c.fR) / d + 2.f);
    else
        h = 60.f * ((c.fR - c.fG) / d + 4.f);

    if (h < 0.f)
        h += 360.f;
}

static SkColor4f FromHSV(float h, float s, float v, float a = 1.f) noexcept
{
    const float c { v * s };
    const float hh { std::fmod(h, 360.f) / 60.f };
    const float x { c * (1.f - std::abs(std::fmod(hh, 2.f) - 1.f)) };
    float r { 0.f }, g { 0.f }, b { 0.f };

    switch (int(hh))
    {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
    }

    const float m { v - c };
    return { r + m, g + m, b + m, a };
}

static std::string Hex(const SkColor4f &c) noexcept
{
    const SkColor color { c.toSkColor() };
    char out[8];
    snprintf(out, sizeof(out), "%02X%02X%02X", SkColorGetR(color), SkColorGetG(color), SkColorGetB(color));
    return out;
}

static std::optional<SkColor4f> ParseHex(std::string text) noexcept
{
    std::erase_if(text, [](char c){ return c == '#' || c == ' '; });

    if (text.size() == 3)
        text = { text[0], text[0], text[1], text[1], text[2], text[2] };

    if (text.size() != 6 || text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return std::nullopt;

    const auto value { std::strtoul(text.c_str(), nullptr, 16) };
    return SkColor4f::FromColor(SkColor(0xFF000000 | value));
}

// A checkerboard: what shows through a color that isn't opaque
static void Checker(SkCanvas &canvas, const SkRect &rect) noexcept
{
    SkPaint light, dark;
    light.setColor(0xFFFFFFFF);
    dark.setColor(0xFFCCCCCC);
    canvas.drawRect(rect, light);
    constexpr SkScalar cell { 5.f };

    for (SkScalar y = rect.top(); y < rect.bottom(); y += cell)
        for (SkScalar x = rect.left() + (int((y - rect.top()) / cell) % 2 ? cell : 0.f); x < rect.right(); x += 2 * cell)
            canvas.drawRect(SkRect::MakeLTRB(x, y, std::min(x + cell, rect.right()), std::min(y + cell, rect.bottom())), dark);
}

/* --------------------------------------------- Bar --------------------------------------------- */

// A gradient with a knob (a channel, the brightness or the opacity)
class MColorPanel::Bar final : public AKCanvas
{
public:
    static constexpr SkScalar Height { 18.f };
    static constexpr SkScalar Track { 10.f };

    Bar(AKNode *parent) noexcept : AKCanvas(parent)
    {
        layout().setHeight(Height);
        layout().setFlex(1.f);
        layout().setMinWidth(40.f);
    }

    std::function<std::vector<SkColor4f>()> stops;  // From left to right
    bool checker { false };                         // Over a checkerboard (the opacity)
    std::function<void(float)> changed;

    void setValue(float value) noexcept
    {
        if (value == m_value)
            return;

        m_value = value;
        redraw();
    }

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override
    {
        canvas.clear(SK_ColorTRANSPARENT);
        // The knob's center goes from end to end of the track: the knob always fits
        const SkScalar knob { Height * 0.5f };
        const SkRect track { SkRect::MakeXYWH(knob, (size.height() - Track) * 0.5f, std::max(0.f, size.width() - 2.f * knob), Track) };
        const SkRRect rr { SkRRect::MakeRectXY(track, Track * 0.5f, Track * 0.5f) };
        canvas.save();
        canvas.clipRRect(rr, true);

        if (checker)
            Checker(canvas, track);

        if (stops)
        {
            const std::vector<SkColor4f> colors { stops() };
            const SkPoint points[2] { { track.left(), 0.f }, { track.right(), 0.f } };
            SkPaint paint;
            paint.setShader(SkGradientShader::MakeLinear(points, colors.data(), nullptr, nullptr, int(colors.size()), SkTileMode::kClamp));
            canvas.drawRect(track, paint);
        }

        canvas.restore();

        SkPaint edge;
        edge.setAntiAlias(true);
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setColor(0x26000000);
        canvas.drawRRect(rr, edge);

        // The knob
        const SkPoint center { track.left() + m_value * track.width(), size.height() * 0.5f };
        SkPaint paint;
        paint.setAntiAlias(true);
        paint.setColor(0x33000000);
        canvas.drawCircle(center.x(), center.y() + 0.5f, knob - 0.5f, paint);
        paint.setColor(SK_ColorWHITE);
        canvas.drawCircle(center.x(), center.y(), knob - 1.f, paint);
    }

    void pointerButtonEvent(const CZPointerButtonEvent &e) override
    {
        AKCanvas::pointerButtonEvent(e);

        if (e.button != BTN_LEFT)
            return;

        m_dragging = e.pressed;
        grabPointer(e.pressed);

        if (e.pressed)
            follow();
    }

    void pointerMoveEvent(const CZPointerMoveEvent &e) override
    {
        AKCanvas::pointerMoveEvent(e);

        if (m_dragging)
            follow();
    }

private:
    void follow() noexcept
    {
        const SkIRect r { worldRect() };
        const SkScalar knob { Height * 0.5f };
        const SkScalar width { std::max(1.f, SkScalar(r.width()) - 2.f * knob) };
        const float value { std::clamp((AKApp::Get()->pointer().pos().x() - r.x() - knob) / width, 0.f, 1.f) };
        setValue(value);

        if (changed)
            changed(value);
    }

    float m_value { 0.f };
    bool m_dragging { false };
};

/* --------------------------------------------- Wheel --------------------------------------------- */

// Hue around (red to the right, counterclockwise), saturation from the middle
class MColorPanel::Wheel final : public AKCanvas
{
public:
    static constexpr SkScalar Size { 200.f };

    Wheel(MColorPanel &panel, AKNode *parent) noexcept : AKCanvas(parent), m_panel(panel)
    {
        layout().setWidth(Size);
        layout().setHeight(Size);
        layout().setAlignSelf(YGAlignCenter);
        layout().setFlexShrink(0.f);
    }

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override
    {
        canvas.clear(SK_ColorTRANSPARENT);
        const SkPoint c { size.width() * 0.5f, size.height() * 0.5f };
        const SkScalar r { radius(size) };
        SkPaint paint;
        paint.setAntiAlias(true);

        // Clockwise on screen: the hues backwards
        const SkColor4f hues[7] { FromHSV(0, 1, 1), FromHSV(300, 1, 1), FromHSV(240, 1, 1), FromHSV(180, 1, 1), FromHSV(120, 1, 1), FromHSV(60, 1, 1), FromHSV(0, 1, 1) };
        paint.setShader(SkGradientShader::MakeSweep(c.x(), c.y(), hues, nullptr, nullptr, 7));
        canvas.drawCircle(c, r, paint);

        const SkColor4f white[2] { SkColors::kWhite, { 1.f, 1.f, 1.f, 0.f } };
        paint.setShader(SkGradientShader::MakeRadial(c, r, white, nullptr, nullptr, 2, SkTileMode::kClamp));
        canvas.drawCircle(c, r, paint);

        paint.setShader(nullptr);
        paint.setColor4f({ 0.f, 0.f, 0.f, 1.f - m_panel.m_v });
        canvas.drawCircle(c, r, paint);

        SkPaint edge;
        edge.setAntiAlias(true);
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setColor(0x26000000);
        canvas.drawCircle(c, r, edge);

        // Where the color is
        const float angle { m_panel.m_h * std::numbers::pi_v<float> / 180.f };
        const SkPoint at { c.x() + std::cos(angle) * m_panel.m_s * r, c.y() - std::sin(angle) * m_panel.m_s * r };
        edge.setStrokeWidth(3.f);
        edge.setColor(0x66000000);
        canvas.drawCircle(at, 5.f, edge);
        edge.setStrokeWidth(1.5f);
        edge.setColor(SK_ColorWHITE);
        canvas.drawCircle(at, 5.f, edge);
    }

    void pointerButtonEvent(const CZPointerButtonEvent &e) override
    {
        AKCanvas::pointerButtonEvent(e);

        if (e.button != BTN_LEFT)
            return;

        m_dragging = e.pressed;
        grabPointer(e.pressed);

        if (e.pressed)
            follow();
    }

    void pointerMoveEvent(const CZPointerMoveEvent &e) override
    {
        AKCanvas::pointerMoveEvent(e);

        if (m_dragging)
            follow();
    }

private:
    static SkScalar radius(const SkSize &size) noexcept { return std::min(size.width(), size.height()) * 0.5f - 2.f; }

    void follow() noexcept
    {
        const SkIRect rect { worldRect() };
        const SkSize size { SkScalar(rect.width()), SkScalar(rect.height()) };
        const SkPoint pos { AKApp::Get()->pointer().pos() - SkPoint::Make(rect.x() + size.width() * 0.5f, rect.y() + size.height() * 0.5f) };
        float h { std::atan2(-pos.y(), pos.x()) * 180.f / std::numbers::pi_v<float> };

        if (h < 0.f)
            h += 360.f;

        const float s { std::clamp(pos.length() / std::max(1.f, radius(size)), 0.f, 1.f) };

        // Chosen from the wheel: not black
        m_panel.choose(h, s, m_panel.m_v > 0.f ? m_panel.m_v : 1.f, m_panel.m_a);
    }

    MColorPanel &m_panel;
    bool m_dragging { false };
};

/* --------------------------------------------- Well --------------------------------------------- */

// The color: opaque at the left, as it is at the right (when it isn't opaque)
class MColorPanel::Well final : public AKCanvas
{
public:
    Well(MColorPanel &panel, AKNode *parent) noexcept : AKCanvas(parent), m_panel(panel)
    {
        layout().setHeight(30.f);
        layout().setFlex(1.f);
    }

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override
    {
        canvas.clear(SK_ColorTRANSPARENT);
        const SkRect rect { SkRect::MakeWH(size.width(), size.height()).makeInset(0.5f, 0.5f) };
        const SkRRect rr { SkRRect::MakeRectXY(rect, 5.f, 5.f) };
        const SkColor4f color { m_panel.color() };
        canvas.save();
        canvas.clipRRect(rr, true);
        SkPaint paint;
        paint.setColor4f({ color.fR, color.fG, color.fB, 1.f });
        canvas.drawRect(rect, paint);

        if (color.fA < 1.f)
        {
            const SkRect half { SkRect::MakeLTRB(rect.centerX(), rect.top(), rect.right(), rect.bottom()) };
            Checker(canvas, half);
            paint.setColor4f(color);
            canvas.drawRect(half, paint);
        }

        canvas.restore();
        SkPaint edge;
        edge.setAntiAlias(true);
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setColor(0x33000000);
        canvas.drawRRect(rr, edge);
    }

private:
    MColorPanel &m_panel;
};

/* --------------------------------------------- Saved --------------------------------------------- */

// A place to keep a color, at the bottom
class MColorPanel::Saved final : public AKCanvas
{
public:
    static constexpr SkScalar Size { 16.f };

    Saved(MColorPanel &panel, AKNode *parent) noexcept : AKCanvas(parent), m_panel(panel)
    {
        layout().setWidth(Size);
        layout().setHeight(Size);
        layout().setFlexShrink(0.f);
    }

    std::optional<SkColor4f> color;

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override
    {
        canvas.clear(SK_ColorTRANSPARENT);
        const SkRect rect { SkRect::MakeWH(size.width(), size.height()).makeInset(0.5f, 0.5f) };
        const SkRRect rr { SkRRect::MakeRectXY(rect, 3.f, 3.f) };

        if (color)
        {
            canvas.save();
            canvas.clipRRect(rr, true);

            if (color->fA < 1.f)
                Checker(canvas, rect);

            SkPaint paint;
            paint.setColor4f(*color);
            canvas.drawRect(rect, paint);
            canvas.restore();
        }

        SkPaint edge;
        edge.setAntiAlias(true);
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setColor(color ? 0x33000000 : 0x26808080);
        canvas.drawRRect(rr, edge);
    }

    void pointerButtonEvent(const CZPointerButtonEvent &e) override
    {
        AKCanvas::pointerButtonEvent(e);

        if (e.pressed)
            return;

        if (e.button == BTN_RIGHT && color)
            color.reset();
        else if (e.button != BTN_LEFT)
            return;
        else if (color)
            return m_panel.chooseRGB(*color);
        else
            color = m_panel.color();

        redraw();
        m_panel.storeSaved();
    }

private:
    MColorPanel &m_panel;
};

/* --------------------------------------------- Panel --------------------------------------------- */

MColorPanel &MColorPanel::Get() noexcept
{
    // Never destroyed: targets may be destroyed after the app
    static MColorPanel *panel { new MColorPanel() };
    return *panel;
}

MColorPanel::~MColorPanel() noexcept = default;

static void Row(AKContainer &row) noexcept
{
    row.layout().setFlexShrink(0.f);
    row.layout().setAlignItems(YGAlignCenter);
    row.layout().setGap(YGGutterColumn, 8.f);
}

static void Label(AKText &text, SkScalar width) noexcept
{
    text.setPassive();
    text.setFontSize(11.f);
    text.setTextColor(AKTheme::SecondaryLabel);
    text.layout().setWidth(width);
    text.layout().setMinWidth(width);
    text.layout().setMaxWidth(width);
    text.layout().setFlexShrink(0.f);
    text.setTruncates(true);
}

MColorPanel::MColorPanel() noexcept : MPanelWindow("Colors")
{
    setTitleCentered(true);
    setClosesOnEscape(true);
    layout().setWidth(Width);
    layout().setPadding(YGEdgeBottom, Padding);
    layout().setGap(YGGutterRow, 10.f);

    for (AKNode *node : std::initializer_list<AKNode*> { &m_modes, &m_wellRow, &m_wheelView, &m_slidersView, &m_alphaRow, &m_savedRow })
        node->layout().setMargin(YGEdgeHorizontal, Padding);

    // The same size whatever is shown (the window doesn't jump)
    for (AKContainer *view : { &m_wheelView, &m_slidersView })
    {
        view->layout().setHeight(Wheel::Size + 10.f + Bar::Height);
        view->layout().setFlexShrink(0.f);
    }

    m_modes.setIconItems({ "donut_large", "tune" });
    m_modes.layout().setAlignSelf(YGAlignCenter);
    m_modes.layout().setFlexShrink(0.f);
    m_modes.onSelected.subscribe(this, [this](size_t i){ setMode(Mode(i)); });

    Row(m_wellRow);
    m_well = std::make_unique<Well>(*this, &m_wellRow);

    // Color Wheel
    m_wheelView.layout().setGap(YGGutterRow, 10.f);
    m_wheel = std::make_unique<Wheel>(*this, &m_wheelView);
    m_brightness = std::make_unique<Bar>(&m_wheelView);
    m_brightness->layout().setFlex(0.f);
    m_brightness->layout().setWidthPercent(100.f);
    m_brightness->stops = [this]{ return std::vector<SkColor4f> { SkColors::kBlack, FromHSV(m_h, m_s, 1.f) }; };
    m_brightness->changed = [this](float v){ choose(m_h, m_s, v, m_a); };
    MHelpTag::Set(m_brightness.get(), "Brightness");

    // Color Sliders
    m_slidersView.layout().setGap(YGGutterRow, 8.f);
    m_slidersKind.layout().setAlignSelf(YGAlignFlexStart);
    m_slidersKind.setSelectedIndex(m_sliders);
    m_slidersKind.onSelected.subscribe(this, [this](size_t i){ setSliders(i); });

    for (size_t i = 0; i < m_channels.size(); i++)
    {
        Channel &ch { m_channels[i] };
        ch.row = std::make_unique<AKContainer>(YGFlexDirectionRow, false, &m_slidersView);
        Row(*ch.row);
        ch.row->insertBefore(&m_hexRow);
        ch.name = std::make_unique<AKText>("", ch.row.get());
        Label(*ch.name, 46.f);
        ch.bar = std::make_unique<Bar>(ch.row.get());
        ch.number = std::make_unique<AKNumberField>(0., 255., 0, ch.row.get());
        ch.number->setFieldWidth(40.f);
        ch.number->layout().setFlexShrink(0.f);

        ch.bar->changed = [this, i](float value){
            SkColor4f c { color() };
            float h { m_h }, s { m_s }, v { m_v };

            if (m_sliders == 0)
                return choose(m_h, 0.f, value, m_a);

            if (m_sliders == 1)
            {
                (i == 0 ? c.fR : i == 1 ? c.fG : c.fB) = value;
                return chooseRGB(c);
            }

            (i == 0 ? h : i == 1 ? s : v) = i == 0 ? value * 360.f : value;
            choose(h, s, v, m_a);
        };
        ch.number->onValueChanged.subscribe(this, [this, i](double value){
            if (m_updating)
                return;

            const float max { float(m_channels[i].number->max()) };
            m_channels[i].bar->changed(float(value) / std::max(1.f, max));
        });
    }

    Row(m_hexRow);
    Label(m_hexName, 70.f);
    m_hex.layout().setWidth(80.f);
    m_hex.onSubmit.subscribe(this, [this](const std::string &text){
        if (const auto c { ParseHex(text) })
            chooseRGB({ c->fR, c->fG, c->fB, m_a });
        else
            updateControls();
    });

    // Opacity
    Row(m_alphaRow);
    Label(m_alphaName, 46.f);
    m_alpha = std::make_unique<Bar>(&m_alphaRow);
    m_alpha->insertBefore(&m_alphaNumber);
    m_alpha->checker = true;
    m_alpha->stops = [this]{ const SkColor4f c { color() }; return std::vector<SkColor4f> { { c.fR, c.fG, c.fB, 0.f }, { c.fR, c.fG, c.fB, 1.f } }; };
    m_alpha->changed = [this](float a){ choose(m_h, m_s, m_v, a); };
    m_alphaNumber.setFieldWidth(40.f);
    m_alphaNumber.layout().setFlexShrink(0.f);
    m_alphaNumber.onValueChanged.subscribe(this, [this](double value){
        if (!m_updating)
            choose(m_h, m_s, m_v, float(value / 100.));
    });

    // Saved colors
    m_savedRow.layout().setFlexShrink(0.f);
    m_savedRow.layout().setJustifyContent(YGJustifySpaceBetween);

    for (size_t i = 0; i < SavedCount; i++)
        m_saved.emplace_back(std::make_unique<Saved>(*this, &m_savedRow));

    MHelpTag::Set(&m_savedRow, "Click an empty square to keep the color, right click to remove it");
    loadSaved();

    setSliders(m_sliders);
    setMode(Mode::Wheel);
    updateControls();
}

void MColorPanel::show(CZObject *owner, const SkColor4f &color, Changed changed, bool showsAlpha, MToplevel *parent) noexcept
{
    m_owner = CZWeak<CZObject>(owner);
    m_changed = std::move(changed);
    setShowsAlpha(showsAlpha);
    setColor(color);

    if (parent && parent != this)
        setParentToplevel(parent);

    setMapped(true);
    activate();
}

MToplevel *MColorPanel::WindowOf(const AKNode &node) noexcept
{
    MSurface *surface { node.scene() ? node.scene()->window() : nullptr };

    while (surface)
    {
        if (auto *toplevel { dynamic_cast<MToplevel*>(surface) })
            return toplevel;

        auto *popup { dynamic_cast<MPopup*>(surface) };
        surface = popup ? popup->parent() : nullptr;
    }

    return nullptr;
}

void MColorPanel::release(CZObject *owner) noexcept
{
    if (m_owner.get() != owner)
        return;

    m_owner = CZWeak<CZObject>();
    m_changed = nullptr;
}

void MColorPanel::setColor(const SkColor4f &c) noexcept
{
    ToHSV(c, m_h, m_s, m_v);
    m_a = m_showsAlpha ? std::clamp(c.fA, 0.f, 1.f) : 1.f;
    updateControls();
}

SkColor4f MColorPanel::color() const noexcept
{
    return FromHSV(m_h, m_s, m_v, m_a);
}

void MColorPanel::setShowsAlpha(bool showsAlpha) noexcept
{
    m_showsAlpha = showsAlpha;
    m_alphaRow.setVisible(showsAlpha);

    if (!showsAlpha)
        m_a = 1.f;
}

void MColorPanel::choose(float h, float s, float v, float a) noexcept
{
    m_h = std::fmod(std::max(0.f, h), 360.f);
    m_s = std::clamp(s, 0.f, 1.f);
    m_v = std::clamp(v, 0.f, 1.f);
    m_a = m_showsAlpha ? std::clamp(a, 0.f, 1.f) : 1.f;
    updateControls();

    const SkColor4f c { color() };
    onColorChanged.notify(c);

    // The target may be gone meanwhile
    if (m_changed && m_owner.get())
        m_changed(c);
}

void MColorPanel::chooseRGB(const SkColor4f &c) noexcept
{
    float h { m_h }, s { 0.f }, v { 0.f };
    ToHSV({ std::clamp(c.fR, 0.f, 1.f), std::clamp(c.fG, 0.f, 1.f), std::clamp(c.fB, 0.f, 1.f), 1.f }, h, s, v);
    choose(h, s, v, c.fA);
}

void MColorPanel::setMode(Mode mode) noexcept
{
    m_mode = mode;
    m_modes.setSelectedIndex(size_t(mode));
    m_wheelView.setVisible(mode == Mode::Wheel);
    m_slidersView.setVisible(mode == Mode::Sliders);
}

void MColorPanel::setSliders(size_t kind) noexcept
{
    m_sliders = std::min<size_t>(kind, 2);
    m_slidersKind.setSelectedIndex(m_sliders);
    static constexpr const char *Names[3][3] { { "Brightness", "", "" }, { "Red", "Green", "Blue" }, { "Hue", "Saturation", "Brightness" } };

    for (size_t i = 0; i < m_channels.size(); i++)
    {
        Channel &ch { m_channels[i] };
        ch.row->setVisible(m_sliders != 0 || i == 0);
        ch.name->setText(Names[m_sliders][i]);
        ch.number->setRange(0., m_sliders == 1 ? 255. : m_sliders == 2 && i == 0 ? 360. : 100.);

        ch.bar->stops = [this, i]{
            const SkColor4f c { color() };

            switch (m_sliders)
            {
            case 0:
                return std::vector<SkColor4f> { SkColors::kBlack, SkColors::kWhite };
            case 1:
                return std::vector<SkColor4f> {
                    { i == 0 ? 0.f : c.fR, i == 1 ? 0.f : c.fG, i == 2 ? 0.f : c.fB, 1.f },
                    { i == 0 ? 1.f : c.fR, i == 1 ? 1.f : c.fG, i == 2 ? 1.f : c.fB, 1.f } };
            default:
                if (i == 0)
                {
                    std::vector<SkColor4f> hues;

                    for (int k = 0; k <= 6; k++)
                        hues.push_back(FromHSV(float(k * 60), std::max(m_s, 0.f), std::max(m_v, 0.f)));

                    return hues;
                }

                return i == 1 ? std::vector<SkColor4f> { FromHSV(m_h, 0.f, m_v), FromHSV(m_h, 1.f, m_v) }
                              : std::vector<SkColor4f> { SkColors::kBlack, FromHSV(m_h, m_s, 1.f) };
            }
        };
    }

    m_hexRow.setVisible(m_sliders == 1);
    updateControls();
}

void MColorPanel::updateControls() noexcept
{
    m_updating = true;
    const SkColor4f c { color() };
    m_well->redraw();
    m_wheel->redraw();
    m_brightness->setValue(m_v);
    m_brightness->redraw();

    for (size_t i = 0; i < m_channels.size(); i++)
    {
        Channel &ch { m_channels[i] };
        const float value { m_sliders == 0 ? m_v : m_sliders == 1 ? (i == 0 ? c.fR : i == 1 ? c.fG : c.fB) : (i == 0 ? m_h / 360.f : i == 1 ? m_s : m_v) };
        ch.bar->setValue(value);
        ch.bar->redraw();
        ch.number->setValue(std::round(value * ch.number->max()));
    }

    if (!m_hex.editor.hasKeyboardFocus())
        m_hex.setText(Hex(c));

    m_alpha->setValue(m_a);
    m_alpha->redraw();
    m_alphaNumber.setValue(std::round(m_a * 100.f));
    m_updating = false;
}

static std::filesystem::path SavedPath() noexcept
{
    const char *config { getenv("XDG_CONFIG_HOME") };
    const char *home { getenv("HOME") };
    const std::filesystem::path dir { config && *config ? std::filesystem::path(config) : std::filesystem::path(home ? home : "/tmp") / ".config" };
    return dir / "cuarzo" / "colors";
}

void MColorPanel::loadSaved() noexcept
{
    std::ifstream file { SavedPath() };
    std::string line;

    for (size_t i = 0; i < m_saved.size() && std::getline(file, line); i++)
    {
        // AARRGGBB, or nothing
        if (line.size() == 8 && line.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos)
            m_saved[i]->color = SkColor4f::FromColor(SkColor(std::strtoul(line.c_str(), nullptr, 16)));
        else
            m_saved[i]->color.reset();

        m_saved[i]->redraw();
    }
}

void MColorPanel::storeSaved() noexcept
{
    const std::filesystem::path path { SavedPath() };
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file { path, std::ios::trunc };

    for (const auto &saved : m_saved)
    {
        if (saved->color)
        {
            char hex[10];
            snprintf(hex, sizeof(hex), "%08X", saved->color->toSkColor());
            file << hex;
        }

        file << '\n';
    }
}
