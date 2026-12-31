#include <CZ/Marco/Roles/MInputPopup.h>
#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/Protocols/InputMethod/MInputMethodPrivate.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Ream/WL/RWLSwapchain.h>

using namespace CZ;

static void TextInputRectangle(void *, zwp_input_popup_surface_v2 *, Int32, Int32, Int32, Int32) {}
static const zwp_input_popup_surface_v2_listener Listener { .text_input_rectangle = &TextInputRectangle };

MInputPopup::MInputPopup(MInputMethod &method) noexcept : MSurface(Role::InputPopup), m_method(&method)
{
    // As MPopover
    setBlurMaterial(MBlurMaterial::Popover);
    setColor(CZAdaptiveColor(0));
    setDecorations(std::make_unique<MShadowDecorations>());
    setBorderRadius(CZBorderRadius::Make(10));

    m_vibrancy.setPassive();
    m_vibrancy.setDisabledColor(AKTheme::WindowBackground);
    m_vibrancy.layout().setPositionType(YGPositionTypeAbsolute);
    m_vibrancy.layout().setPosition(YGEdgeLeft, 0.f);
    m_vibrancy.layout().setPosition(YGEdgeTop, 0.f);
    m_vibrancy.layout().setWidthPercent(100.f);
    m_vibrancy.layout().setHeightPercent(100.f);
    m_vibrancy.insertBefore(&content);

    content.layout().setPadding(YGEdgeAll, Padding);
    content.layout().setGap(YGGutterRow, 8.f);
    setSlot(&content);
}

MInputPopup::~MInputPopup() noexcept
{
    unsetRole();
}

void MInputPopup::unsetRole() noexcept
{
    if (!m_popup)
        return;

    if (m_method)
        m_method->imp()->popups.erase(this);

    // Without contents, so the surface can get the role again
    wl_surface_attach(wlSurface(), nullptr, 0, 0);
    wl_surface_commit(wlSurface());
    zwp_input_popup_surface_v2_destroy(m_popup);
    m_popup = nullptr;
    imp()->flags.remove(Imp::HasBufferAttached);
    imp()->setMapped(false);
}

void MInputPopup::onUpdate() noexcept
{
    MSurface::onUpdate();

    if (!imp()->flags.has(Imp::UserMapped) || !m_method || !m_method->active() || !m_method->imp()->method)
    {
        unsetRole();
        return;
    }

    if (!m_popup)
    {
        m_popup = zwp_input_method_v2_get_input_popup_surface(m_method->imp()->method, wlSurface());
        zwp_input_popup_surface_v2_add_listener(m_popup, &Listener, this);
        m_method->imp()->popups.insert(this);
        imp()->setMapped(true);
    }

    if (imp()->tmpFlags.has(Imp::ScaleChanged))
        imp()->flags.add(Imp::ForceUpdate);

    render();
}

void MInputPopup::render() noexcept
{
    // Waiting for a frame: nothing to prepare yet, update() is called again when it's due
    if (!ShouldUpdate(*this)) return;

    auto app { MApp::Get() };
    scene().root()->layout().calculate();

    const bool sizeChanged { imp()->resizeBuffer(CalculatedSize(*this)) };
    const bool repaint { !imp()->flags.has(Imp::HasBufferAttached) || sizeChanged || target()->isDirty() ||
                         target()->bakedNodesScale() != scale() || changes().testAnyOf(CHDecorationMargins) };

    if (!repaint)
    {
        wl_surface_commit(wlSurface());
        return;
    }

    SkRegion outDamage, outOpaque, outInvisible;
    auto ssImage { AcquireImage(*this) };

    if (!ssImage)
        return;

    PrepareTarget(*this, *ssImage, &outDamage, &outOpaque, &outInvisible, sizeChanged);
    scene().render(target());
    HandleBackgroundBlur(*this);
    AttachInputRegion(*this);
    AttachOpaqueRegion(*this, outOpaque);
    AttachInvisibleRegion(*this, outInvisible);
    PresentImage(*this, *ssImage, outDamage);
}
