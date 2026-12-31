#include <CZ/Marco/Nodes/MDragBadge.h>
#include <CZ/AK/AKTheme.h>

using namespace CZ;

MDragBadge::MDragBadge(AKNode *parent) noexcept :
    AKRoundSolidColor(AKTheme::ControlAccent, CZBorderRadius::Make(9), parent),
    text("", this)
{
    setPassive();
    layout().setPositionType(YGPositionTypeAbsolute);
    layout().setHeight(18.f);
    layout().setPadding(YGEdgeHorizontal, 8.f);
    layout().setAlignItems(YGAlignCenter);
    text.setFontSize(11.f);
    text.setTextColor(AKTheme::White);
    setVisible(false);
}

void MDragBadge::show(const std::string &string) noexcept
{
    text.setText(string);
    setVisible(true);
}

void MDragBadge::moveTo(SkPoint pos) noexcept
{
    if (!parent())
        return;

    layout().setPosition(YGEdgeLeft, pos.x() - float(parent()->worldRect().x()) + 12.f);
    layout().setPosition(YGEdgeTop, pos.y() - float(parent()->worldRect().y()) + 8.f);
}
