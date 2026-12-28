#include <CZ/Marco/Nodes/MMenuAction.h>
#include <CZ/AK/AKTheme.h>

#include <CZ/Marco/Nodes/MMenuView.h>
#include <cmath>

using namespace CZ;

static constexpr SkScalar kCheckSize { 10.f };

// Longer titles (e.g. the address of an untitled page) end with an ellipsis
static constexpr SkScalar kMaxTextWidth { 600.f };

// A filled check mark in a 12x12 box (scaled to the node).
static SkPath CheckPath() noexcept
{
    SkPath path;
    path.moveTo(0.5f, 6.5f);
    path.lineTo(2.f, 5.f);
    path.lineTo(4.5f, 7.5f);
    path.lineTo(10.f, 2.f);
    path.lineTo(11.5f, 3.5f);
    path.lineTo(4.5f, 10.5f);
    path.close();
    return path;
}

MMenuAction::MMenuAction(const std::string &text, AKNode *parent) noexcept :
    MMenuItem(parent),
    check(CheckPath(), this),
    text(text, this),
    spacer(YGFlexDirectionColumn, false, this)
{
    check.setPassive();
    check.setSizeMode(AKPath::ScalePath);
    check.setVisible(false);

    this->text.setPassive();
    this->text.layout().setMaxWidth(kMaxTextWidth);
    this->text.setTruncates(true);
    spacer.layout().setFlex(10.f);
    applyColors();
    itemReady();
}

void MMenuAction::setText(const std::string &text) noexcept
{
    this->text.setText(text);
}

void MMenuAction::applyStyle(const MMenuStyle &style) noexcept
{
    MMenuItem::applyStyle(style);
    const SkScalar k { style.scale };
    layout().setPadding(YGEdgeTop, style.paddingTop * k);
    layout().setPadding(YGEdgeBottom, style.paddingBottom * k);
    layout().setPadding(YGEdgeHorizontal, style.paddingHorizontal * k);
    check.layout().setWidth(kCheckSize * k);
    check.layout().setHeight(kCheckSize * k);
    text.layout().setMaxWidth(kMaxTextWidth * k);
    text.setFontSize(style.fontSize * k);
    text.setFontStyle(SkFontStyle(style.fontWeight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));

    if (icon)
    {
        icon->layout().setWidth(style.iconSize * k);
        icon->layout().setHeight(style.iconSize * k);
    }

    if (shortcut)
        shortcut->setFontSize(style.fontSize * k);

    if (chevron)
        chevron->setSize(Int32(std::round(style.iconSize * k)));
}

void MMenuAction::makeIcon(bool tinted) noexcept
{
    m_iconTinted = tinted;

    if (!icon)
    {
        icon = std::make_unique<AKImageFrame>();
        icon->setPassive();
        icon->setAlignment(CZAlignCenter);
        icon->setSizeMode(AKImageFrame::SizeMode::Contain);
        icon->insertBefore(&text);
        applyStyle(menuView() ? menuView()->style() : MMenuStyle {});
    }

    icon->enableReplaceImageColor(tinted);
    applyColors();
}

void MMenuAction::setIcon(std::shared_ptr<RImage> image, bool tinted) noexcept
{
    if (!image)
        return icon.reset();

    makeIcon(tinted);
    icon->setImage(image);
}

void MMenuAction::setIconProvider(AKImageFrame::ImageProvider provider, bool tinted) noexcept
{
    if (!provider)
        return icon.reset();

    makeIcon(tinted);
    icon->setImageProvider(std::move(provider));
}

void MMenuAction::setAsyncIconProvider(AKImageFrame::AsyncImageProvider provider, bool tinted) noexcept
{
    if (!provider)
        return icon.reset();

    makeIcon(tinted);
    icon->setAsyncImageProvider(std::move(provider));
}

void MMenuAction::setShortcut(const HNShortcut &value) noexcept
{
    if (value.empty())
        return shortcut.reset();

    if (!shortcut)
    {
        shortcut = std::make_unique<MMenuShortcut>(this);
        applyStyle(menuView() ? menuView()->style() : MMenuStyle {});
    }

    shortcut->setShortcut(value);
    applyColors();
}

void MMenuAction::setSubmenu(MMenu *menu) noexcept
{
    m_submenu = menu;
    showChevron(menu != nullptr);
}

void MMenuAction::showChevron(bool shown) noexcept
{
    if (!shown)
        return chevron.reset();

    if (!chevron)
    {
        chevron = std::make_unique<AKFontIcon>("chevron_right", 16, this);
        chevron->setPassive();
        chevron->layout().setMargin(YGEdgeRight, -4.f); // Closer to the edge, like macOS's
        applyStyle(menuView() ? menuView()->style() : MMenuStyle {});
    }

    applyColors();
}

void MMenuAction::setEnabled(bool enabled) noexcept
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    applyColors();
}

void MMenuAction::setChecked(bool checked) noexcept
{
    m_checked = checked;
    setCheckGutterVisible(m_gutter);
}

void MMenuAction::setCheckGutterVisible(bool visible) noexcept
{
    m_gutter = visible;

    // The gutter keeps its width even when unchecked, so titles stay aligned.
    check.setVisible(m_gutter || m_checked);
    check.setOpacity(m_checked ? 1.f : 0.f);
}

void MMenuAction::setHover(bool hover) noexcept
{
    if (m_hover == hover)
        return;

    m_hover = hover;
    applyColors();
}

void MMenuAction::applyColors() noexcept
{
    const bool highlighted { m_hover && m_enabled };
    const CZAdaptiveColor label { highlighted ? AKTheme::White : m_enabled ? AKTheme::Text : AKTheme::TertiaryLabel };
    text.setTextColor(label);
    check.setColor(label);

    if (icon && m_iconTinted)
        icon->setColor(label);

    if (shortcut) // Always as faint as a tertiary label
        shortcut->setTextColor(highlighted ? CZAdaptiveColor(0x42FFFFFF) : AKTheme::TertiaryLabel);

    if (chevron)
        chevron->setColor(label);
}
