#include <CZ/Marco/MLog.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/AK/Events/AKVibrancyEvent.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>

using namespace CZ;

bool MVibrancyView::event(const CZEvent &event) noexcept
{
    if (event.type() == AKVibrancyEvent::Type::Vibrancy)
    {
        const auto &e { static_cast<const AKVibrancyEvent&>(event) };
        m_vibrancyEnabled = (e.state == AKVibrancyState::Enabled);
        MLog(CZDebug, "Vibrancy {}", m_vibrancyEnabled);
        applyColor();
        return true;
    }

    return AKSolidColor::event(event);
}

MVibrancyView::MVibrancyView(AKNode *parent) noexcept :
    AKSolidColor(0x00000000, parent)
{
    applyColor();
}

MVibrancyView::~MVibrancyView() noexcept = default;

void MVibrancyView::applyColor() noexcept
{
    // While vibrancy is enabled the fill is transparent so the blur shows through; otherwise it
    // falls back to the disabled color resolved for the current color scheme (rounded: by a node
    // behind the children, this one stays transparent).
    const bool rounded { m_borderRadius != CZBorderRadius::Make(0) };
    setColor(m_vibrancyEnabled || rounded ? CZAdaptiveColor(0x00000000) : m_disabledColor);

    if (!rounded || m_vibrancyEnabled)
    {
        if (m_roundFill)
            m_roundFill->setVisible(false);

        return;
    }

    if (!m_roundFill)
    {
        m_roundFill = std::make_unique<AKRoundSolidColor>(m_disabledColor, m_borderRadius, this);
        m_roundFill->setPassive();
        m_roundFill->layout().setPositionType(YGPositionTypeAbsolute);
        // The whole view, not inside its padding (where an absolute node without insets goes)
        m_roundFill->layout().setPosition(YGEdgeAll, 0.f);
    }

    // Below the children (some may have been added since)
    if (!children().empty() && children().front() != m_roundFill.get())
        m_roundFill->insertBefore(children().front());

    m_roundFill->setBackgroundColor(m_disabledColor);
    m_roundFill->setBorderRadius(m_borderRadius);
    m_roundFill->setVisible(true);
}

void MVibrancyView::setBorderRadius(const CZBorderRadius &radius) noexcept
{
    if (m_borderRadius == radius)
        return;

    m_borderRadius = radius;
    applyColor();
}

void MVibrancyView::setDisabledColor(CZAdaptiveColor color) noexcept
{
    if (m_disabledColor == color)
        return;

    m_disabledColor = color;

    if (!m_vibrancyEnabled)
        applyColor();
}
