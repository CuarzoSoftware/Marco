#include <CZ/Marco/Nodes/MSidebar.h>
#include <algorithm>

using namespace CZ;

MSidebar::MSidebar(AKNode *parent) noexcept : MVibrancyView(parent)
{
    layout().setFlexDirection(YGFlexDirectionColumn);
    layout().setHeightPercent(100.f);
    layout().setFlexShrink(0.f);
    layout().setWidth(m_width);
    layout().setMinWidth(m_minWidth);

    header.userCaps.add(UCWindowMove);
    header.layout().setHeight(HeaderHeight);
    header.layout().setFlexShrink(0.f);
    header.layout().setAlignItems(YGAlignCenter);
    header.layout().setPadding(YGEdgeLeft, HeaderPadding);
    header.layout().setPadding(YGEdgeRight, HeaderPadding);
    header.enableChildrenClipping(false);

    content.layout().setFlex(1.f);

    m_handle.setRange(m_minWidth, m_maxWidth);
    m_handle.onResized.subscribe(this, [this](SkScalar width){ setWidth(width); });
}

void MSidebar::setWidth(SkScalar width) noexcept
{
    width = std::clamp(width, m_minWidth, m_maxWidth);

    if (width == m_width)
        return;

    m_width = width;
    layout().setWidth(width);
    onWidthChanged.notify(width);
}

void MSidebar::setWidthRange(SkScalar minWidth, SkScalar maxWidth) noexcept
{
    m_minWidth = std::max(0.f, minWidth);
    m_maxWidth = std::max(m_minWidth, maxWidth);
    layout().setMinWidth(m_minWidth);
    m_handle.setRange(m_minWidth, m_maxWidth);
    setWidth(m_width);
}

void MSidebar::setResizable(bool resizable) noexcept
{
    m_resizable = resizable;
    m_handle.setVisible(resizable);

    if (!resizable)
        m_handle.stop();
}
