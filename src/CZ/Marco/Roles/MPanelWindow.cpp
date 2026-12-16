#include <CZ/Marco/Roles/MPanelWindow.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>

using namespace CZ;

MPanelWindow::MPanelWindow(const std::string &title) noexcept : MToplevel()
{
    layout().setFlexDirection(YGFlexDirectionColumn);
    setKeyboardFocusable(true);

    // Transparent: the background view shows the blur (or its fallback color)
    setColor(CZAdaptiveColor(0));
    setBlurMaterial(MBlurMaterial::Popover);
    background.setPassive();
    background.setDisabledColor(AKTheme::WindowBackground);
    background.layout().setPositionType(YGPositionTypeAbsolute);
    background.layout().setPosition(YGEdgeLeft, 0.f);
    background.layout().setPosition(YGEdgeTop, 0.f);
    background.layout().setWidthPercent(100.f);
    background.layout().setHeightPercent(100.f);

    titleBar.userCaps.add(UCWindowMove);
    titleBar.layout().setHeight(TitleBarHeight);
    titleBar.layout().setFlexShrink(0.f);
    titleBar.layout().setAlignItems(YGAlignCenter);
    titleBar.layout().setPadding(YGEdgeHorizontal, 10.f);
    titleBar.layout().setGap(YGGutterColumn, 8.f);

    for (AKContainer *side : { &titleLeading, &titleTrailing })
    {
        side->userCaps.add(UCWindowMove);
        side->layout().setFlexShrink(0.f);
        side->layout().setAlignItems(YGAlignCenter);
    }

    windowButtons.layout().setFlexShrink(0.f);
    titleTrailing.layout().setJustifyContent(YGJustifyFlexEnd);
    titleBox.setPassive();
    titleBox.layout().setFlex(1.f);
    titleBox.layout().setMinWidth(0.f);
    titleBox.layout().setJustifyContent(YGJustifyCenter);
    titleText.setPassive();
    titleText.setFontSize(13.f);
    titleText.setFontStyle(SkFontStyle(SkFontStyle::kBold_Weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
    titleText.setTextColor(AKTheme::WindowFrameText);
    titleText.setTruncates(true);
    titleText.layout().setFlexShrink(1.f);
    titleText.layout().setMinWidth(0.f);
    setTitleSideWidth(3 * AKTheme::WindowButtonSize.width() + 2 * AKTheme::WindowButtonGap);
    setPanelTitle(title);
}

void MPanelWindow::setPanelTitle(const std::string &title) noexcept
{
    setTitle(title);
    titleText.setText(title);
}

void MPanelWindow::setTitleCentered(bool centered) noexcept
{
    m_centered = centered;
    titleTrailing.setVisible(centered);
    titleBox.layout().setJustifyContent(centered ? YGJustifyCenter : YGJustifyFlexStart);
}

void MPanelWindow::setTitleSideWidth(SkScalar width) noexcept
{
    titleLeading.layout().setWidth(width);
    titleTrailing.layout().setWidth(width);
}

void MPanelWindow::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
{
    MToplevel::keyboardKeyEvent(e);

    if (m_closesOnEscape && e.isPressed && e.code == KEY_ESC)
        setMapped(false);
}
