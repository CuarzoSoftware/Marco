#include <CZ/Marco/MApp.h>
#include <CZ/Marco/MScreen.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <memory>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Nodes/AKButton.h>
#include <CZ/AK/Nodes/AKButtonGroup.h>
#include <CZ/AK/Nodes/AKSolidColor.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKTextInput.h>
#include <CZ/AK/Nodes/AKWindowButtonGroup.h>
#include <CZ/AK/Nodes/AKScroll.h>
#include <CZ/AK/Effects/AKEdgeShadow.h>
#include <CZ/AK/Effects/AKBackgroundBlurEffect.h>
#include <CZ/AK/Events/AKVibrancyEvent.h>
#include <CZ/AK/AKTheme.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Ream/RCore.h>
#include <CZ/Ream/RDevice.h>
#include <CZ/Ream/RImage.h>
#include <CZ/AK/AKIconFont.h>
#include <CZ/AK/Nodes/AKFontIcon.h>
#include <CZ/AK/Nodes/AKNinePatch.h>
#include <CZ/XDG/XDGKit.h>
#include <CZ/Core/Events/CZColorSchemeEvent.h>
#include <CZ/skia/core/SkColor.h>
#include <iostream>

using namespace CZ;

static std::shared_ptr<XDGKit> xdg;

class SideMenu : public MVibrancyView
{
public:
    SideMenu(AKNode *parent = nullptr) :
        MVibrancyView(parent)
    {
        userCaps.add(UCWindowMove);
        layout().setMinWidth(200);
        layout().setMaxWidth(600);
        layout().setHeightPercent(100);
        layout().setWidth(250);

        windowButtons.layout().setPositionType(YGPositionTypeAbsolute);
        windowButtons.layout().setPosition(YGEdgeTop, 20.f);
        windowButtons.layout().setPosition(YGEdgeLeft, 20.f);
    }

    void startResize() noexcept
    {
        prevParentMaxWidth = parent()->layout().maxWidth();
        parent()->layout().setMaxWidth(parent()->layout().calculatedWidth());
        prevMaxWidth = layout().maxWidth();
        float prevFlex = layout().flex();
        layout().setFlex(100000.f);
        layout().calculate();
        layout().setMaxWidth(layout().calculatedWidth());
        layout().setFlex(prevFlex);

        resizeStartWidth = worldRect().width();
        resizeStartPointerX = AKApp::Get()->pointer().pos().x();
        resizing = true;
    }

    void updateResize() noexcept
    {
        if (!resizing) return;
        layout().setWidth(
            std::max(0.f, std::min(resizeStartWidth + AKApp::Get()->pointer().pos().x() - resizeStartPointerX, layout().maxWidth().value)));
    }

    void stopResize() noexcept
    {
        if (!resizing) return;
        resizing = false;
        parent()->layout().setMaxWidthYGValue(prevParentMaxWidth);
        layout().setMaxWidthYGValue(prevMaxWidth);
        //app()->pointer().setCursor(CZCursorShape::Default);

        /*MToplevel *win { dynamic_cast<MToplevel*>(window()) };
        if (win)
            win->setMinSize(win->minContentSize());*/
    }

    AKWindowButtonGroup windowButtons { this };

    YGValue prevMaxWidth, prevParentMaxWidth;
    Int32 resizeStartWidth;
    Int32 resizeStartPointerX;
    bool resizing { false };
};

class RightContainer : public AKSolidColor
{
public:

    RightContainer(AKNode *parent = nullptr) :
        AKSolidColor(AKTheme::WindowBackground, parent)
    {
        exitButton.setBackgroundColor(AKTheme::SystemRed);

        toggleButton.setToggleable(true);
        toggleButton.setBackgroundColor(AKTheme::SystemGreen);

        // Single-selection scheme switcher; start on Light (the app's default scheme).
        schemeGroup.setToggleMode(AKButtonGroup::ToggleMode::Single);
        lightButton.setToggled(true);

        // Icon-only: hide the labels (setVisible(false) => display:none, so no leftover layout gap).
        lightButton.textNode().setVisible(false);
        darkButton.textNode().setVisible(false);

        // Park it on the right of the (centered-title) top bar, vertically centered in its 52px.
        schemeGroup.layout().setPositionType(YGPositionTypeAbsolute);
        schemeGroup.layout().setPosition(YGEdgeRight, 16.f);
        schemeGroup.layout().setPosition(YGEdgeTop, 10.f);
        layout().setMinWidth(250);
        layout().setMinHeight(250);
        layout().setFlex(1.f);
        enableChildrenClipping(false);

        leftShadow.setCursor(CZCursorShape::ResizeColumn);
        leftShadow.enableDiminishOpacityOnInactive(true);
        shadow.enableDiminishOpacityOnInactive(true);
        topbar.enableChildrenClipping(false);
        topbar.layout().setPositionType(YGPositionTypeAbsolute);
        topbar.layout().setPosition(YGEdgeTop, 0);
        topbar.layout().setAlignItems(YGAlignCenter);
        topbar.layout().setJustifyContent(YGJustifyCenter);
        topbar.layout().setHeight(52);
        topbar.layout().setWidthPercent(100);
        topbar.userCaps.add(UCWindowMove);
        helloWorld.setFontStyle(
            SkFontStyle(SkFontStyle::kExtraBold_Weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
        helloWorld.setFontSize(14);
        helloWorld.setTextColor(AKTheme::Label); // adaptive: follows the light/dark scheme switch
        helloWorld.enableDiminishOpacityOnInactive(true);
        body.slot()->layout().setGap(YGGutterAll, 16.f);
        body.slot()->layout().setPadding(YGEdgeAll, 32.f);
        body.slot()->layout().setPadding(YGEdgeTop, 52.f + 32.f);
        body.verticalBar().layout().setPadding(YGEdgeTop, 54.f);
        /*
        body.slot()->layout().setFlex(1.f);
        body.slot()->layout().setAlignItems(YGAlignCenter);
        body.slot()->layout().setJustifyContent(YGJustifyCenter);
        */
        auto *device { RCore::Get()->mainDevice() };
        auto fmt { device->textureFormats().formats().find(DRM_FORMAT_ARGB8888) };
        kay.setImage(RImage::LoadFile(AKAssetsDir() / "logo.png", *fmt));
        kay.layout().setMargin(YGEdgeBottom, 12.f);
        kay.layout().setMinWidth(120);
        kay.layout().setMinHeight(120);
        kay.layout().setFlex(1.f);
        kay.layout().setWidthPercent(100);
        kay.setSizeMode(AKImageFrame::SizeMode::Contain);
        disabledButton.setEnabled(false);
        hiddenButton.layout().setPositionType(YGPositionTypeAbsolute);
        hiddenButton.layout().setPosition(YGEdgeLeft, 1500.f);

        /*
        const std::vector<std::string> iconNames {
            "firefox",
            "vscode",
            "spotify",
            "chrome",
            "foot",
            "qtcreator",
            "discord",
            "gimp",
            "gedit"
        };

        RImageConstraints cons {};
        cons.caps[device] = RImageCap_Src;

        for (auto &iconName : iconNames)
        {
            const auto *xdgIcon { xdg->iconThemeManager().findIcon(iconName, 256, 1, XDGIcon::SVG, { "WhiteSur", "" }) };

            if (!xdgIcon)
                continue;

            auto image { RImage::LoadFile(xdgIcon->getPath(XDGIcon::SVG), *fmt, {256, 256}, &cons) };

            for (size_t i = 0; i < 10; i++)
            {
                auto *icon = new AKImageFrame(image, &body);
                icon->layout().setWidthPercent(100);
                icon->layout().setHeight(256);
            }
        }*/
    }

    AKScroll body { this };
    AKEdgeShadow leftShadow { CZEdgeLeft, this };
    AKImageFrame kay { nullptr, &body };
    AKButton changeTransform { "Change Transform: Normal", &body };
    AKButton changeAlignment { "Change Alignment: Center", &body };
    AKButton changeSizeMode { "Change Size Mode: Contain", &body };

    AKButton cursorButton { "Cursor: Default", "ads_click", &body };
    AKButton builtinDecorationsButton { "Toggle built-in decorations", "star", &body };
    AKButton decorationsButton { "Toggle decoration mode", &body };
    AKButton newWindowButton { "New Child Window", "add_circle", &body };
    AKButton mapButton { "Unmap for 1 sec", "visibility_off", &body };
    AKButton maximizeButton { "Toggle Maximized", "open_in_full", &body };
    AKButton fullscreenButton { "Toggle Fullscreen", "fullscreen", &body };
    AKButton minimizeButton { "Minimize", "minimize", &body };
    AKButton disabledButton { "Disabled Button", "block", &body };
    AKButton toggleButton { "Toggle: Off", "toggle_on", &body };
    AKButton exitButton { "Exit", "exit_to_app", &body };

    AKButton hiddenButton { "Hidden", &body };
    AKTextInput textField { "", &body };
    AKTextInput textField2 { "", &body };
    AKTextInput textField3 { "", &body };

    AKSolidColor topbar { 0x00000000, this };

    // Single-selection, icon-only color-scheme switcher in the top bar. Declared after topbar so it
    // exists when its buttons are parented to it.
    AKButtonGroup schemeGroup { &topbar };
    AKButton lightButton { "Light", "light_mode", &schemeGroup };
    AKButton darkButton  { "Dark",  "dark_mode",  &schemeGroup };

    AKBackgroundBlurEffect inAppBlur { /*&topbar*/ };
    AKText helloWorld { "🚀 Hello World!" , &topbar };
    AKEdgeShadow shadow { CZEdgeBottom, &topbar };
};

class Window : public MToplevel
{
public:

    Window() noexcept : MToplevel()
    {
        rightContainer.leftShadow.installEventFilter(this);
        layout().setFlexDirection(YGFlexDirectionRow);
        layout().setWidth(800);
        layout().setHeight(600);
        setColor(CZAdaptiveColor(0));
        //setColor(MApp::Get()->wl.backgroundBlurManager ? 0x00FFFFFF : 0xffF0F0F0);
        setTitle("Hello world!");
        rightContainer.topbar.addBackgroundEffect(&rightContainer.inAppBlur);

        rightContainer.changeTransform.onClick.subscribe(this, [this](auto){

            CZTransform t { rightContainer.kay.transform() };

            if (t == CZTransform::Flipped270)
                t = CZTransform::Normal;
            else
                t = static_cast<CZTransform>((int)t + 1);

            rightContainer.changeTransform.textNode().setText(std::format("Change Transform: {}", CZ::TransformString(t)));
            rightContainer.kay.setTransform(t);
        });

        rightContainer.changeAlignment.onClick.subscribe(this, [this](auto){

            static int i { 0 };
            static constexpr CZAlignment aligs[]
            {
                CZAlignCenter,
                CZAlignLeft,
                CZAlignTop,
                CZAlignRight,
                CZAlignBottom,
                CZAlignTopLeft,
                CZAlignTopRight,
                CZAlignBottomRight,
                CZAlignBottomLeft
            };

            if (i == 8) i = 0;
            else i ++;

            rightContainer.changeAlignment.textNode().setText(std::format("Change Alignment {}", CZ::AlignmentString(aligs[i])));
            rightContainer.kay.setAlignment(aligs[i]);
        });

        rightContainer.changeSizeMode.onClick.subscribe(this, [this](auto){

            if (rightContainer.kay.sizeMode() == AKImageFrame::SizeMode::Contain)
            {
                rightContainer.changeSizeMode.textNode().setText("Change Size Mode: Cover");
                rightContainer.kay.setSizeMode(AKImageFrame::SizeMode::Cover);
            }
            else if (rightContainer.kay.sizeMode() == AKImageFrame::SizeMode::Cover)
            {
                rightContainer.changeSizeMode.textNode().setText("Change Size Mode: Fill");
                rightContainer.kay.setSizeMode(AKImageFrame::SizeMode::Fill);
            }
            else if (rightContainer.kay.sizeMode() == AKImageFrame::SizeMode::Fill)
            {
                rightContainer.changeSizeMode.textNode().setText("Change Size Mode: Contain");
                rightContainer.kay.setSizeMode(AKImageFrame::SizeMode::Contain);
            }
        });

        rightContainer.cursorButton.onClick.subscribe(this, [this](const auto &){
            if (cursor == 34)
                cursor = 0;
            else
                cursor++;

            if (cursor == 0)
            {
                rightContainer.cursorButton.setCursor(std::nullopt);
                rightContainer.cursorButton.textNode().setText("Cursor: Invisible");
            }
            else
            {
                rightContainer.cursorButton.setCursor((CZCursorShape)cursor);
                rightContainer.cursorButton.textNode().setText("Cursor: " + CZCursorShapeString((CZCursorShape)cursor));
            }
        });

        rightContainer.newWindowButton.onClick.subscribe(this, [this](const auto &){
            Window *newWin = new Window();
            newWin->setMapped(true);
            CZWeak<MToplevel> ref(this);
            newWin->onMappedChanged.subscribe(newWin, [ref, newWin](){
                if (ref && newWin->mapped())
                    newWin->setParentToplevel(ref);
            });
        });

        rightContainer.builtinDecorationsButton.onClick.subscribe(this, [this](const auto &){
            if (decorations())
                setDecorations(nullptr);
            else
                setDecorations(std::make_unique<MShadowDecorations>());
        });

        rightContainer.decorationsButton.onClick.subscribe(this, [this](const auto &) {
            setDecorationMode(decorationMode() == ClientSide ? ServerSide : ClientSide);
        });

        rightContainer.maximizeButton.onClick.subscribe(this, [this](const auto &){
            setMaximized(!maximized());
        });

        rightContainer.fullscreenButton.onClick.subscribe(this, [this](const auto &){
            setFullscreen(!fullscreen());
        });

        rightContainer.minimizeButton.onClick.subscribe(this, [this](const auto &){
            setMinimized();
        });

        rightContainer.exitButton.onClick.subscribe(&rightContainer.exitButton, [](const auto &){
            exit(0);
        });

        rightContainer.toggleButton.onToggled.subscribe(this, [this](bool on){
            rightContainer.toggleButton.textNode().setText(on ? "Toggle: On" : "Toggle: Off");
        });

        // Each scheme button sends a CZColorSchemeEvent to the window's scene, which propagates it to
        // the whole node tree. setToggled(true) keeps the clicked one selected (single-select group).
        rightContainer.lightButton.onClick.subscribe(this, [this](const auto &){
            rightContainer.lightButton.setToggled(true);
            CZColorSchemeEvent e { CZColorScheme::Light };
            CZCore::Get()->sendEvent(e, scene());
        });

        rightContainer.darkButton.onClick.subscribe(this, [this](const auto &){
            rightContainer.darkButton.setToggled(true);
            CZColorSchemeEvent e { CZColorScheme::Dark };
            CZCore::Get()->sendEvent(e, scene());
        });

        rightContainer.mapButton.onClick.subscribe(this, [this](const auto &){
            setMapped(false);
            CZTimer::OneShot(1000, [this](CZTimer*){
                setMapped(true);
            });
        });

        onDecorationModeChanged.subscribe(this, [this](){
            rightContainer.topbar.setVisible(decorationMode() == ClientSide);
        });

    }

    void windowStateEvent(const CZWindowStateEvent &e) override
    {
        MToplevel::windowStateEvent(e);

        if (activated())
        {
            rightContainer.topbar.addBackgroundEffect(&rightContainer.inAppBlur);
            rightContainer.topbar.setColor(CZAdaptiveColor(0x00000000));
        }
        else
        {
            rightContainer.topbar.removeBackgroundEffect(&rightContainer.inAppBlur);
            rightContainer.topbar.setColor(CZAdaptiveColor(0xFFe6e7e7, 0xFF323232));
        }
    }

    bool eventFilter(const CZEvent &event, CZObject &target) noexcept override
    {
        /*
        if (&target == &rightContainer.leftShadow)
        {
            if (event.type() == CZEvent::Type::PointerButton)
            {
                const auto &e { static_cast<const CZPointerButtonEvent&>(event) };
                if (e.pressed)
                {
                    rightContainer.leftShadow.enablePointerGrab(true);
                    leftMenu.startResize();
                }
                else
                {
                    rightContainer.leftShadow.enablePointerGrab(false);
                    leftMenu.stopResize();
                }
            }
            else if (event.type() == CZEvent::PointerMove)
            {
                leftMenu.updateResize();
            }
            else if (event.type() == CZEvent::PointerLeave)
            {
                rightContainer.leftShadow.enablePointerGrab(false);
                leftMenu.stopResize();
            }
        }*/

        return MToplevel::eventFilter(event, target);
    }

    SideMenu leftMenu { this };
    RightContainer rightContainer { this };
    UInt32 cursor { 1 };
};

int main()
{
    setenv("CZ_CORE_LOG_LEVEL", "6", 0);
    setenv("CZ_KAY_LOG_LEVEL", "6", 0);
    setenv("CZ_MARCO_LOG_LEVEL", "6", 0);
    setenv("CZ_REAM_LOG_LEVEL", "3", 0);
    setenv("CZ_REAM_GAPI", "GL", 0);

    xdg = XDGKit::Make();
    auto app { MApp::Make() };

    if (!app) return 1;

    app->setAppId("org.Cuarzo.marco-basic");

    app->onScreenPlugged.subscribe(app.get(), [](MScreen &screen){
        std::cout << "New Screen! " << screen.props().name << std::endl;
    });

    app->onScreenUnplugged.subscribe(app.get(), [](MScreen &screen){
        std::cout << "Bye bye Screen! " << screen.props().name << std::endl;
    });

    Window window;
    window.setMapped(true);

    return app->run();
}
