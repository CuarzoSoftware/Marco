#include <CZ/Marco/Roles/MDialog.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/Core/Events/CZCloseEvent.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Core/Events/CZLayoutEvent.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <linux/input-event-codes.h>
#include <algorithm>
#include <unistd.h>

using namespace CZ;

static std::string s_defaultIcon;
static CZAdaptiveColor s_defaultTile { 0 };

MDialog::MDialog(const std::string &titleText, const std::string &messageText) noexcept : MToplevel()
{
    // Transparent: the background view shows the blur (or its fallback color)
    setColor(CZAdaptiveColor(0));
    setBlurMaterial(MBlurMaterial::Popover);
    layout().setWidth(Width);

    background.setPassive();
    background.setDisabledColor(AKTheme::WindowBackground);
    background.layout().setPositionType(YGPositionTypeAbsolute);
    background.layout().setPosition(YGEdgeLeft, 0.f);
    background.layout().setPosition(YGEdgeTop, 0.f);
    background.layout().setWidthPercent(100.f);
    background.layout().setHeightPercent(100.f);

    body.layout().setPadding(YGEdgeAll, Padding);
    body.layout().setGap(YGGutterRow, 10.f);
    body.layout().setAlignItems(YGAlignStretch);
    body.layout().setWidthPercent(100.f);

    // Dragging the dialog anywhere (but its controls) moves it
    body.userCaps.add(UCWindowMove);

    icon.layout().setAlignSelf(YGAlignFlexStart);
    icon.setVisible(false);

    if (!s_defaultIcon.empty())
        setIcon(s_defaultIcon, s_defaultTile);

    title.setFontSize(13.f);
    title.setFontStyle(SkFontStyle(SkFontStyle::kBold_Weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
    title.setTextColor(AKTheme::Label);
    title.setSelectable(false);
    title.setWrapWidth(Width - 2.f * Padding);

    message.setFontSize(11.f);
    message.setTextColor(AKTheme::Label);
    message.setSelectable(false);
    message.setWrapWidth(Width - 2.f * Padding);

    content.layout().setGap(YGGutterRow, 8.f);

    buttons.layout().setJustifyContent(YGJustifyFlexEnd);
    buttons.layout().setGap(YGGutterColumn, 8.f);
    buttons.layout().setMargin(YGEdgeTop, 6.f);

    setDialogTitle(titleText);
    setMessage(messageText);

    // Closed by the compositor (or the user): rejected
    onBeforeClose.subscribe(this, [this](const CZCloseEvent &){ reject(); });
}

MDialog::~MDialog()
{
    m_buttons.clear();
    m_owned.clear();
}

void MDialog::setDialogTitle(const std::string &text) noexcept
{
    title.setText(text);
    title.setVisible(!text.empty());
    setTitle(text);
}

void MDialog::layoutEvent(const CZLayoutEvent &e)
{
    MToplevel::layoutEvent(e);

    // The texts wrap at the dialog's width (it may be changed, e.g. layout().setWidth())
    const SkScalar wrap { std::max(1.f, layout().calculatedWidth() - 2.f * Padding) };

    if (title.wrapWidth() != wrap)
    {
        title.setWrapWidth(wrap);
        message.setWrapWidth(wrap);
    }
}

void MDialog::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
{
    MToplevel::keyboardKeyEvent(e);

    // Tab, Shift+Tab: the next or previous field
    if (e.isPressed && e.code == KEY_TAB && !CZKeymap::CtrlHeld() && !CZKeymap::AltHeld())
    {
        AKCoreTextEditor::FocusNext(this, CZKeymap::ShiftHeld());
        return;
    }

    const bool accepts { e.code == KEY_ENTER || e.code == KEY_KPENTER };

    if (!e.isPressed || (!accepts && e.code != KEY_ESC))
        return;

    // A field's own: the app decides what they do (its onSubmit, onCancel)
    if (auto *editor { dynamic_cast<AKCoreTextEditor*>(scene().keyboardFocus()) }; editor && editor->editable())
        return;

    // Not from its own event: what the buttons do may destroy it
    CZTimer::OneShot(0, [ref { CZWeak<MDialog>(this) }, accepts](CZTimer*){
        if (ref && ref->mapped())
            accepts ? ref->accept() : ref->reject();
    });
}

void MDialog::setMessage(const std::string &text) noexcept
{
    message.setText(text);
    message.setVisible(!text.empty());
}

void MDialog::SetDefaultIcon(const std::string &iconName, CZAdaptiveColor tileColor) noexcept
{
    s_defaultIcon = iconName;
    s_defaultTile = tileColor;
}

void MDialog::setIcon(const std::string &iconName, CZAdaptiveColor tileColor) noexcept
{
    icon.icon.setIconFromName(iconName);
    icon.setTileColor(tileColor);
    icon.setVisible(!iconName.empty());
}

AKButton &MDialog::addButton(const std::string &text, Role role, std::function<bool()> action) noexcept
{
    auto &b { m_buttons.emplace_back(std::make_unique<Button>()) };
    b->button = std::make_unique<AKButton>(text, &buttons);
    b->role = role;
    b->action = std::move(action);
    b->button->layout().setMinWidth(72.f);

    // The default one with the accent color, the others plain (like macOS)
    b->button->setStyle(role == Role::Default ? AKButton::Style::Accent : AKButton::Style::Secondary);

    if (role != Role::Default)
        b->button->setBackgroundColor(CZAdaptiveColor(0x1F000000, 0x2EFFFFFF)); // Translucent: visible over the blur

    Button *raw { b.get() };
    b->button->onClick.subscribe(this, [this, raw](const auto &){ trigger(*raw); });
    return *raw->button;
}

void MDialog::open(MToplevel &parent) noexcept
{
    setParentToplevel(&parent);

    // Mapped with the size of its content (texts, buttons): else the first configure may give it
    // less and the buttons are clipped. Wider if it was asked for (layout().setWidth())
    const YGValue wanted { layout().width() };
    const SkScalar width { std::max({ SkScalar(minContentSize().width()), Width, wanted.unit == YGUnitPoint ? wanted.value : 0.f }) };

    fit(width);

    // For Return and Escape (a field may take it)
    setKeyboardFocusable(true);
    setKeyboardFocus(true);
    setMapped(true);
}

void MDialog::fit(SkScalar width) noexcept
{
    // The buttons may need more than the usual width: the texts then take less lines
    title.setWrapWidth(width - 2.f * Padding);
    message.setWrapWidth(width - 2.f * Padding);
    m_contentSize = minContentSize();
    layout().setWidth(width);
    layout().setHeight(m_contentSize.height());
}

void MDialog::onUpdate() noexcept
{
    // Like MMenu: what the content needs now, compared with the last time (not with the size it
    // has, which the compositor may have chosen: asking again for another one would loop)
    if (m_contentSize.width() >= 0)
        if (const SkISize content { minContentSize() }; content != m_contentSize)
            fit(std::max(SkScalar(content.width()), layout().calculatedWidth()));

    MToplevel::onUpdate();
}

void MDialog::close() noexcept
{
    setMapped(false);
}

void MDialog::trigger(Button &button) noexcept
{
    if (button.action && !button.action())
        return;

    close();
}

void MDialog::accept() noexcept
{
    for (auto &b : m_buttons)
        if (b->role == Role::Default && b->button->enabled())
            return trigger(*b);
}

void MDialog::reject() noexcept
{
    for (auto &b : m_buttons)
        if (b->role == Role::Cancel)
            return trigger(*b);

    close();
}
