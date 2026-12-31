#include <CZ/Marco/Roles/MAboutWindow.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/AssetBroker/ABCore.h>
#include <CZ/AssetBroker/ABIconKey.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <CZ/Core/Events/CZPointerLeaveEvent.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/Utils/CZProcess.h>
#include <utility>
#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-names.h>
#include <xkbcommon/xkbcommon.h>

using namespace CZ;

static constexpr SkScalar LabelsWidth { 86.f };

/// A text clicked to open its URL.
class MAboutWindow::Link final : public AKText
{
public:
    Link(const std::string &text, const std::string &url, MAboutWindow &window, AKNode *parent) noexcept :
        AKText(text, parent), m_url(url), m_window(window)
    {
        setCursor(CZCursorShape::Pointer);
        setTextColor(AKTheme::Link);
        setInputRegion(nullptr); // Texts ignore the pointer by default
    }

protected:
    void pointerButtonEvent(const CZPointerButtonEvent &e) override
    {
        AKText::pointerButtonEvent(e);

        if (e.button != BTN_LEFT)
            return;

        if (e.pressed)
            m_pressed = true;
        else if (std::exchange(m_pressed, false) && m_window.openUrl)
            m_window.openUrl(m_url);
    }

    void pointerLeaveEvent(const CZPointerLeaveEvent &e) override
    {
        AKText::pointerLeaveEvent(e);
        m_pressed = false;
    }

private:
    std::string m_url;
    MAboutWindow &m_window;
    bool m_pressed { false };
};

MAboutWindow::Info MAboutWindow::Info::Cuarzo(const std::string &repository) noexcept
{
    static const std::string GitHub { "github.com/CuarzoSoftware/" };
    const std::string url { "https://" + GitHub + repository };
    Info info;
    info.details = { { "Developer", "Eduardo Hopperdietzel" } };

    if (repository.empty())
        info.details.push_back({ "License", "GNU LGPL 2.1" });
    else
    {
        info.details.push_back({ "Contact", "ehopperdietzel@gmail.com", "mailto:ehopperdietzel@gmail.com" });
        info.details.push_back({ "Source Code", GitHub + repository, url });
        info.details.push_back({ "Report a Bug", "Issues on GitHub", url + "/issues" });
        info.details.push_back({ "License", "GNU LGPL 2.1", url + "/blob/main/LICENSE" });
    }

    info.details.push_back({ "Part of", "Cuarzo Desktop", "https://" + GitHub + "Cuarzo" });
    info.copyright = "Copyright © 2026 Eduardo Hopperdietzel";
    return info;
}

MAboutWindow::MAboutWindow(const Info &info) noexcept : MToplevel()
{
    setTitle("About " + info.name);
    openUrl = [](const std::string &url){ CZProcess::SpawnDetached({ "xdg-open", url }); };

    // Transparent: m_main shows the blur (or its fallback color)
    setColor(CZAdaptiveColor(0));
    setBlurMaterial(MBlurMaterial::Popover);

    layout().setFlexDirection(YGFlexDirectionColumn);
    layout().setWidth(Width);
    m_main.layout().setFlexDirection(YGFlexDirectionColumn);
    m_main.layout().setWidthPercent(100.f);
    m_main.layout().setFlexGrow(1.f);
    m_main.setDisabledColor(AKTheme::WindowBackground);
    m_main.userCaps.add(UCWindowMove);

    m_bar.layout().setHeight(36.f);
    m_bar.layout().setFlexShrink(0.f);
    m_bar.layout().setAlignItems(YGAlignCenter);
    m_bar.layout().setPadding(YGEdgeHorizontal, 12.f);
    m_bar.userCaps.add(UCWindowMove);

    m_body.layout().setAlignItems(YGAlignCenter);
    m_body.layout().setPadding(YGEdgeHorizontal, Padding);
    m_body.layout().setPadding(YGEdgeBottom, 24.f);
    m_body.userCaps.add(UCWindowMove);

    /* The app */

    // As the dock shows it (its entry's Icon first), else the icon its info names
    ABIconKey key { ABIconKey::App(MApp::Get()->appId()) };

    if (!info.icon.empty())
        key.names.insert(key.names.begin(), info.icon);

    m_icon.setImageProvider(ABCore::IconProvider(key));
    m_icon.layout().setWidth(IconSize);
    m_icon.layout().setHeight(IconSize);
    m_icon.layout().setFlexShrink(0.f);

    m_name.setText(info.name);
    m_name.setFontSize(20.f);
    m_name.setFontStyle(SkFontStyle(SkFontStyle::kBold_Weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
    m_name.setTextColor(AKTheme::Label);
    m_name.layout().setMargin(YGEdgeTop, 10.f);

    m_version.setText("Version " + info.version);
    m_version.setVisible(!info.version.empty());
    m_version.setFontSize(11.f);
    m_version.setTextColor(AKTheme::SecondaryLabel);
    m_version.layout().setMargin(YGEdgeTop, 3.f);

    m_description.setFontSize(12.f);
    m_description.setTextColor(AKTheme::Label);
    m_description.setSelectable(false);
    m_description.setTextAlign(skia::textlayout::TextAlign::kCenter);
    m_description.setWrapWidth(Width - 2.f * Padding);
    m_description.setText(info.description);
    m_description.setVisible(!info.description.empty());
    m_description.layout().setMargin(YGEdgeTop, 14.f);

    /* Who makes it: the labels in a column, aligned to what they tell */

    m_details.layout().setMargin(YGEdgeTop, 16.f);
    m_details.layout().setGap(YGGutterRow, 5.f);
    m_details.layout().setWidthPercent(100.f);
    m_details.setVisible(!info.details.empty());

    for (const Detail &detail : info.details)
    {
        auto row { std::make_unique<AKContainer>(YGFlexDirectionRow, false, &m_details) };
        row->layout().setGap(YGGutterColumn, 8.f);
        auto side { std::make_unique<AKContainer>(YGFlexDirectionRow, false, row.get()) };
        side->layout().setWidth(LabelsWidth);
        side->layout().setFlexShrink(0.f);
        side->layout().setJustifyContent(YGJustifyFlexEnd);
        auto label { std::make_unique<AKText>(detail.label, side.get()) };
        label->setFontSize(11.f);
        label->setTextColor(AKTheme::SecondaryLabel);
        auto text { detail.url.empty() ? std::make_unique<AKText>(detail.text, row.get()) : std::make_unique<Link>(detail.text, detail.url, *this, row.get()) };
        text->setFontSize(11.f);

        if (detail.url.empty())
            text->setTextColor(AKTheme::Label);

        text->setTruncates(true);
        text->layout().setFlexShrink(1.f);

        m_nodes.push_back(std::move(row));
        m_nodes.push_back(std::move(side));
        m_nodes.push_back(std::move(label));
        m_nodes.push_back(std::move(text));
    }

    m_copyright.setText(info.copyright);
    m_copyright.setVisible(!info.copyright.empty());
    m_copyright.setFontSize(10.f);
    m_copyright.setTextColor(AKTheme::TertiaryLabel);
    m_copyright.layout().setMargin(YGEdgeTop, 18.f);

    setKeyboardFocusable(true);
}

MAboutWindow::~MAboutWindow()
{
    // The children first
    while (!m_nodes.empty())
        m_nodes.pop_back();
}

void MAboutWindow::open(const std::string &activationToken) noexcept
{
    if (!mapped())
    {
        // Always the size of its content
        layout().setHeight(minContentSize().height());
        const SkISize size { SkISize::Make(Int32(Width), minContentSize().height()) };
        setMinSize(size);
        setMaxSize(size);
        setKeyboardFocus(true);
        setMapped(true);
    }

    activate(activationToken);
}

void MAboutWindow::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
{
    MToplevel::keyboardKeyEvent(e);

    if (!e.isPressed)
        return;

    if (e.code == KEY_ESC || (CZKeymap::CtrlHeld() && e.code == KEY_W))
        setMapped(false);
}
