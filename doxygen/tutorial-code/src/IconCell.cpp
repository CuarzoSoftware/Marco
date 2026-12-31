#include "IconCell.h"
#include "Themes.h"
#include <CZ/AK/AKTheme.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AssetBroker/ABCore.h>
#include <CZ/Core/Events/CZPointerMoveEvent.h>
#include <linux/input-event-codes.h>

IconCell::IconCell() :
    m_highlight(SK_ColorTRANSPARENT, CZBorderRadius::Make(8), this)
{
    layout().setAlignItems(YGAlignCenter);
    layout().setJustifyContent(YGJustifyCenter);
    layout().setGap(YGGutterAll, 8.f);
    layout().setPadding(YGEdgeHorizontal, 4.f);

    // Behind the rest, as big as the cell
    m_highlight.layout().setPositionType(YGPositionTypeAbsolute);
    m_highlight.layout().setWidthPercent(100.f);
    m_highlight.layout().setHeightPercent(100.f);
    m_highlight.layout().setPosition(YGEdgeLeft, 0.f);
    m_highlight.layout().setPosition(YGEdgeTop, 0.f);

    m_name.setFontSize(11.f);
    m_name.setTruncates(true);
    m_name.layout().setMaxWidthPercent(100.f);
}

void IconCell::show(const std::string &theme, const std::string &icon, size_t index, bool selected, float size)
{
    m_index = index;
    m_highlight.setBackgroundColor(selected ? AKTheme::UnemphasizedSelectedContentBackground : CZAdaptiveColor(SK_ColorTRANSPARENT));
    m_image.layout().setWidth(size);
    m_image.layout().setHeight(size);
    m_name.setText(icon);
    m_image.setAsyncImageProvider(ABCore::AsyncIconProvider(Themes::Key(theme, icon)));
}

void IconCell::pointerButtonEvent(const CZPointerButtonEvent &event)
{
    AKContainer::pointerButtonEvent(event);

    if (event.pressed)
        onPressed.notify(m_index, event);

    if (event.button != BTN_LEFT)
        return;

    m_press.reset();
    grabPointer(event.pressed); // Get its moves until it's released, also outside of the cell

    if (event.pressed)
    {
        m_press = event;
        m_pressPos = AKApp::Get()->pointer().pos();
    }

    if (event.pressed && m_doubleClick.press())
        onDoubleClicked.notify();
}

void IconCell::pointerMoveEvent(const CZPointerMoveEvent &event)
{
    AKContainer::pointerMoveEvent(event);

    // Moved a bit with the button held: it's a drag, not a click
    if (!m_press || SkPoint::Distance(event.pos, m_pressPos) < 6.f)
        return;

    const CZPointerButtonEvent press { *m_press };
    m_press.reset();
    grabPointer(false);
    onDragged.notify(m_index, press);
}
