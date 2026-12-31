#include "Preview.h"
#include "Themes.h"
#include <CZ/AK/AKTheme.h>
#include <CZ/AssetBroker/ABCore.h>
#include <CZ/skia/core/SkCanvas.h>
#include <CZ/skia/core/SkPaint.h>

void Checkerboard::draw(SkCanvas &canvas, const SkSize &size)
{
    const float side { 12.f };
    const bool dark { colorScheme() == CZColorScheme::Dark };

    SkPaint paint;
    paint.setColor(dark ? 0xFF3A3A3A : 0xFFE4E4E4);
    canvas.clear(dark ? 0xFF2A2A2A : 0xFFFFFFFF);
    setOpaque(); // Nothing shows through it: what's behind isn't drawn

    for (int y = 0; y * side < size.height(); y++)
        for (int x = y % 2; x * side < size.width(); x += 2)
            canvas.drawRect(SkRect::MakeXYWH(x * side, y * side, side, side), paint);
}

Preview::Preview()
{
    layout().setWidth(400.f);
    layout().setHeight(400.f);
    setMinSize({ 200, 200 });
    setKeyboardFocusable(true);
    setKeepsKeyboardFocus(true);
    setClosesOnEscape(true);

    m_board.layout().setFlex(1.f);
    m_board.layout().setPadding(YGEdgeAll, 32.f);
    m_image.layout().setFlex(1.f);
}

void Preview::show(const std::string &theme, const std::string &icon)
{
    setPanelTitle(icon);
    m_image.setImageProvider(ABCore::IconProvider(Themes::Key(theme, icon)));

    if (mapped())
        activate();
    else
        setMapped(true);
}
