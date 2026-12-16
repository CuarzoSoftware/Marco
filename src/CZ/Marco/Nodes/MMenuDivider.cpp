#include <CZ/Marco/Nodes/MMenuDivider.h>
#include <CZ/AK/AKTheme.h>

#include <cmath>

using namespace CZ;

MMenuDivider::MMenuDivider(AKNode *parent) noexcept :
    MMenuItem(parent),
    line(AKTheme::Separator, this)
{
    layout().setFlexDirection(YGFlexDirectionColumn);
    layout().setAlignItems(YGAlignStretch);

    line.setPassive();
    line.layout().setHeight(1.f);
    itemReady();
}

void MMenuDivider::applyStyle(const MMenuStyle &style) noexcept
{
    layout().setMargin(YGEdgeVertical, 4.f * style.scale);
    layout().setPadding(YGEdgeHorizontal, style.paddingHorizontal * style.scale);
    layout().setGap(YGGutterAll, 6.f * style.scale);

    if (title)
        title->setFontSize(std::round(style.fontSize * 0.75f) * style.scale);
}

void MMenuDivider::setTitle(const std::string &text) noexcept
{
    if (text.empty())
        title.reset();
    else if (title)
    {
        title->setText(text);
        return;
    }
    else
    {
        title = std::make_unique<AKText>(text, this);
        title->setPassive();
        title->setTextColor(AKTheme::TertiaryLabel);
        title->setFontStyle(SkFontStyle::Bold());
    }

    itemReady(); // Dividers with a title aren't hidden
}
