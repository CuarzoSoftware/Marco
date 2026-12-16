#include <CZ/AK/Nodes/AKTextInput.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Marco/Private/MToplevelPrivate.h>
#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/Protocols/XdgActivation/xdg-activation-v1-client.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Marco/MTheme.h>

#include <CZ/Core/Events/CZLayoutEvent.h>
#include <CZ/Core/Events/CZWindowStateEvent.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <CZ/Core/Events/CZCloseEvent.h>
#include <CZ/Core/CZCore.h>
#include <algorithm>
#include <CZ/AK/AKLog.h>

#include <CZ/Ream/RSurface.h>
#include <CZ/Ream/WL/RWLSwapchain.h>

using namespace CZ;

MToplevel::MToplevel() noexcept : MSurface(Role::Toplevel)
{
    m_imp = std::make_unique<Imp>(*this);
    root()->installEventFilter(this);
    imp()->laterTimer.setCallback([this](CZTimer*){
        for (auto &fn : std::exchange(imp()->later, {}))
            fn();
    });
    auto app { MApp::Get() };

    if (app->wl.xdgWmBase.version() < 5)
        imp()->pendingWMCaps = imp()->currentWMCaps = { WindowMenuCap | MinimizeCap | MaximizeCap | FullscreenCap };

    imp()->xdgSurface = xdg_wm_base_get_xdg_surface(app->wl.xdgWmBase, wlSurface());
    xdg_surface_add_listener(imp()->xdgSurface, &Imp::xdgSurfaceListener, this);
    imp()->xdgToplevel = xdg_surface_get_toplevel(imp()->xdgSurface);
    xdg_toplevel_add_listener(imp()->xdgToplevel, &Imp::xdgToplevelListener, this);
    xdg_toplevel_set_app_id(imp()->xdgToplevel, appId().c_str());

    app->onAppIdChanged.subscribe(this, [this](){
        xdg_toplevel_set_app_id(imp()->xdgToplevel, appId().c_str());
    });

    onMappedChanged.subscribe(this, [this](){

        if (mapped() && imp()->keepsKeyboardFocus && !scene().keyboardFocus())
            setKeyboardFocus(true);

        if (!mapped())
            return;

        if (!childToplevels().empty())
        {
            MSurface::imp()->flags.add(MSurface::Imp::PendingChildren | MSurface::Imp::ForceUpdate);
            update();

            for (const auto &child : childToplevels())
            {
                child->MSurface::imp()->flags.add(MSurface::Imp::PendingParent | MSurface::Imp::ForceUpdate);
                child->update();
            }
        }

        if (parentToplevel() || imp()->imported)
        {
            MSurface::imp()->flags.add(MSurface::Imp::PendingParent | MSurface::Imp::ForceUpdate);
            update();
        }
    });

    /* Default decorations: shadow + rounded corners. */
    auto shadow { std::make_unique<MShadowDecorations>() };
    imp()->shadow.reset(shadow.get());
    setDecorations(std::move(shadow));
    applyDecorationsState();
    updateShadowParams();
}

MToplevel::~MToplevel() noexcept
{
    imp()->later.clear();
    imp()->menu.reset();
    imp()->dialog.reset();

    // Child popups must be destroyed before their parent's role.
    while (!imp()->childPopups.empty())
    {
        MPopup *child { *imp()->childPopups.begin() };
        child->imp()->destroy();
        child->setParent(nullptr);
    }

    setParentToplevel(nullptr);
    imp()->destroyImported();

    if (imp()->xdgDecoration)
    {
        zxdg_toplevel_decoration_v1_destroy(imp()->xdgDecoration);
        imp()->xdgDecoration = nullptr;
    }

    xdg_toplevel_destroy(imp()->xdgToplevel);
    xdg_surface_destroy(imp()->xdgSurface);
}

void MToplevel::setMaximized(bool maximized) noexcept
{
    // Before it's mapped the capabilities aren't known yet (they come with the first configure):
    // asked anyway, so the first configure already has the state (e.g. a window reopened as it was)
    if (mapped() && !wmCapabilities().has(MaximizeCap))
        return;

    if (maximized)
        xdg_toplevel_set_maximized(imp()->xdgToplevel);
    else
        xdg_toplevel_unset_maximized(imp()->xdgToplevel);
}

bool MToplevel::maximized() const noexcept
{
    return states().has(CZWinMaximized);
}

void MToplevel::setFullscreen(bool fullscreen, MScreen *screen) noexcept
{
    // Before it's mapped the capabilities aren't known yet (they come with the first configure):
    // asked anyway, so the first configure already has the state (e.g. a window reopened as it was)
    if (mapped() && !wmCapabilities().has(FullscreenCap))
        return;

    if (fullscreen)
        xdg_toplevel_set_fullscreen(imp()->xdgToplevel, screen ? screen->wlOutput() : nullptr);
    else
        xdg_toplevel_unset_fullscreen(imp()->xdgToplevel);
}

bool MToplevel::fullscreen() const noexcept
{
    return states().has(CZWinFullscreen);
}

void MToplevel::setMinimized() noexcept
{
    if (!wmCapabilities().has(MinimizeCap))
        return;

    xdg_toplevel_set_minimized(imp()->xdgToplevel);
}

void MToplevel::setMinSize(const SkISize &size) noexcept
{
    imp()->minSize = size;

    if (imp()->minSize.fWidth < 0) imp()->minSize.fWidth = 0;
    if (imp()->minSize.fHeight < 0) imp()->minSize.fHeight = 0;

    xdg_toplevel_set_min_size(imp()->xdgToplevel, imp()->minSize.fWidth, imp()->minSize.fHeight);

    layout().setMinWidth(imp()->minSize.fWidth == 0 ? YGUndefined : imp()->minSize.fWidth);
    layout().setMinHeight(imp()->minSize.fHeight == 0 ? YGUndefined : imp()->minSize.fHeight);
}

const SkISize &MToplevel::minSize() const noexcept
{
    return imp()->minSize;
}

void MToplevel::setMaxSize(const SkISize &size) noexcept
{
    imp()->maxSize = size;

    if (imp()->maxSize.fWidth < 0) imp()->maxSize.fWidth = 0;
    if (imp()->maxSize.fHeight < 0) imp()->maxSize.fHeight = 0;

    xdg_toplevel_set_max_size(imp()->xdgToplevel, imp()->maxSize.fWidth, imp()->maxSize.fHeight);

    layout().setMaxWidth(imp()->maxSize.fWidth == 0 ? YGUndefined : imp()->maxSize.fWidth);
    layout().setMaxHeight(imp()->maxSize.fHeight == 0 ? YGUndefined : imp()->maxSize.fHeight);
}

const SkISize &MToplevel::maxSize() const noexcept
{
    return imp()->maxSize;
}

const SkISize &MToplevel::suggestedSize() const noexcept
{
    return imp()->currentSuggestedSize;
}

const SkISize &MToplevel::suggestedBounds() const noexcept
{
    return imp()->currentSuggestedBounds;
}

void MToplevel::suggestedSizeChanged()
{
    if (suggestedSize().width() == 0)
    {
        if (layout().width().value == 0.f || layout().width().value == YGUndefined)
            layout().setWidthAuto();
    }
    else
        layout().setWidth(suggestedSize().width());

    if (suggestedSize().height() == 0)
    {
        if (layout().height().value == 0.f || layout().height().value == YGUndefined)
            layout().setHeightAuto();
    }
    else
        layout().setHeight(suggestedSize().height());

    onSuggestedSizeChanged.notify();
}

void MToplevel::suggestedBoundsChanged()
{
    onSuggestedSizeChanged.notify();
}

CZBitset<CZWindowState> MToplevel::states() const noexcept
{
    return imp()->currentStates;
}

void MToplevel::setTitle(const std::string &title)
{
    if (this->title() == title)
        return;

    xdg_toplevel_set_title(imp()->xdgToplevel, title.c_str());
    imp()->title = title;
    onTitleChanged.notify();
}

const std::string &MToplevel::title() const noexcept
{
    return imp()->title;
}

void MToplevel::setAppId(const std::string &appId) noexcept
{
    if (imp()->appId == appId)
        return;

    imp()->appId = appId;

    if (imp()->xdgToplevel)
        xdg_toplevel_set_app_id(imp()->xdgToplevel, this->appId().c_str());
}

const std::string &MToplevel::appId() const noexcept
{
    return imp()->appId.empty() ? MApp::Get()->appId() : imp()->appId;
}

CZBitset<MToplevel::WMCapabilities> MToplevel::wmCapabilities() const noexcept
{
    return imp()->currentWMCaps;
}

void MToplevel::setAllowedCapabilities(CZBitset<WMCapabilities> caps) noexcept
{
    if (imp()->allowedCaps.get() == caps.get())
        return;

    imp()->allowedCaps = caps;
    update(); // The window buttons (see Imp::syncWindowButtons())
}

CZBitset<MToplevel::WMCapabilities> MToplevel::allowedCapabilities() const noexcept
{
    return imp()->allowedCaps;
}

CZBitset<MToplevel::WMCapabilities> MToplevel::availableCapabilities() const noexcept
{
    CZBitset<WMCapabilities> caps { wmCapabilities().get() & imp()->allowedCaps.get() };
    const SkISize &min { imp()->minSize }, &max { imp()->maxSize };

    if (max.width() > 0 && max.height() > 0 && min == max)
        caps.remove(MaximizeCap | FullscreenCap);

    if (parentToplevel() || imp()->imported)
        caps.remove(FullscreenCap);

    return caps;
}

bool MToplevel::showWindowMenu(const CZInputEvent &event, const SkIPoint &pos) noexcept
{
    if (!wmCapabilities().has(WindowMenuCap))
        return false;

    xdg_toplevel_show_window_menu(imp()->xdgToplevel, MApp::Get()->wl.seat, event.serial, pos.x(), pos.y());
    return true;
}

namespace
{
    // An activation token on its way: used on this window once the compositor sends it
    struct ActivationRequest
    {
        CZWeak<MToplevel> window;
        xdg_activation_token_v1 *token { nullptr };
    };

    void ActivationTokenDone(void *data, xdg_activation_token_v1 *token, const char *string)
    {
        auto *request { static_cast<ActivationRequest*>(data) };
        auto app { MApp::Get() };

        if (request->window && request->window->mapped() && app && app->wl.activation)
            xdg_activation_v1_activate(app->wl.activation, string, request->window->wlSurface());

        xdg_activation_token_v1_destroy(token);
        delete request;
    }

    const xdg_activation_token_v1_listener ActivationTokenListener { ActivationTokenDone };
}

bool MToplevel::activate(const std::string &token) noexcept
{
    auto app { MApp::Get() };

    if (!app->wl.activation || !mapped() || !wlSurface())
        return false;

    if (!token.empty())
    {
        xdg_activation_v1_activate(app->wl.activation, token.c_str(), wlSurface());
        return true;
    }

    auto *request { new ActivationRequest };
    request->window.reset(this);
    request->token = xdg_activation_v1_get_activation_token(app->wl.activation);
    xdg_activation_token_v1_add_listener(request->token, &ActivationTokenListener, request);

    // The user's latest action (a click or a key) is the trigger: the compositor checks it went to us
    const auto &button { AKApp::Get()->pointer().history().button };
    const auto &key { AKApp::Get()->keyboard().history().key };
    const UInt32 serial { std::max(button.serial, key.serial) };

    if (serial != 0)
        xdg_activation_token_v1_set_serial(request->token, serial, app->wl.seat);

    if (!appId().empty())
        xdg_activation_token_v1_set_app_id(request->token, appId().c_str());

    // The surface asking, not the one to activate: compositors refuse it unless it has the focus
    wl_surface *from { wlSurface() };
    const AKScene *focus { AKApp::Get()->keyboard().focus() };

    for (MSurface *surface : app->surfaces())
        if (&surface->scene() == focus && surface->wlSurface())
            from = surface->wlSurface();

    xdg_activation_token_v1_set_surface(request->token, from);
    xdg_activation_token_v1_commit(request->token);
    return true;
}

MToplevel::DecorationMode MToplevel::decorationMode() const noexcept
{
    return imp()->currentDecorationMode;
}

void MToplevel::setDecorationMode(DecorationMode mode) noexcept
{
    if (mode == ClientSide)
    {
        if (imp()->xdgDecoration)
        {
            zxdg_toplevel_decoration_v1_destroy(imp()->xdgDecoration);
            imp()->xdgDecoration = nullptr;
            update();
        }

        imp()->pendingDecorationMode = ClientSide;

        if (imp()->pendingDecorationMode != imp()->currentDecorationMode)
        {
            imp()->currentDecorationMode = ClientSide;
            decorationModeChanged();
        }
    }
    else
    {
        auto app { MApp::Get() };

        if (!app->wl.xdgDecorationManager)
            return;

        const bool wasMapped { mapped() };

        if (!imp()->xdgDecoration)
        {
            if (wasMapped)
                imp()->unmap();

            imp()->xdgDecoration = zxdg_decoration_manager_v1_get_toplevel_decoration(app->wl.xdgDecorationManager, imp()->xdgToplevel);
            zxdg_toplevel_decoration_v1_add_listener(imp()->xdgDecoration, &imp()->xdgDecorationListener, this);
            zxdg_toplevel_decoration_v1_set_mode(imp()->xdgDecoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);

            if (wasMapped)
                setMapped(true);
        }
        else
        {
            zxdg_toplevel_decoration_v1_set_mode(imp()->xdgDecoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
        }

        update();
    }
}

void MToplevel::applyDecorationsState() noexcept
{
    // Decorations are only shown with ClientSide decorations on a non-fullscreen window.
    enableDecorations(decorationMode() == ClientSide && !states().has(CZWinFullscreen));

    // Round the content corners while decorated; square them off otherwise (fullscreen/server-side).
    const Int32 r { decorationsActive() ? MTheme::CSDBorderRadius : 0 };
    setBorderRadius(CZBorderRadius(r));
}

void MToplevel::decorationsChanged() noexcept
{
    // Adding/removing decorations changes decorationsActive(), so re-derive the border radius.
    applyDecorationsState();
}

void MToplevel::updateShadowParams() noexcept
{
    if (!imp()->shadow)
        return;

    // The shadow itself is activation-agnostic; the toplevel drives its look: a larger, softer
    // shadow while focused and a smaller one while unfocused.
    if (activated())
    {
        imp()->shadow->setRadius(MTheme::CSDShadowActiveRadius);
        imp()->shadow->setOffset({ 0, MTheme::CSDShadowActiveOffsetY });
    }
    else
    {
        imp()->shadow->setRadius(MTheme::CSDShadowInactiveRadius);
        imp()->shadow->setOffset({ 0, MTheme::CSDShadowInactiveOffsetY });
    }
}

bool MToplevel::setParentToplevel(MToplevel *parent) noexcept
{
    if (parent == parentToplevel())
        return true;

    if (parent)
    {
        MToplevel *tl = parent;

        while (tl)
        {
            if (tl == this) return false;
            tl = tl->parentToplevel();
        }

        if (imp()->parentToplevel)
            imp()->parentToplevel->imp()->childToplevels.erase(this);

        // TODO: handle later
        imp()->parentToplevel.reset(parent);
        parent->imp()->childToplevels.insert(this);
        parent->MSurface::imp()->flags.add(MSurface::Imp::PendingChildren);
        MSurface::imp()->flags.add(MSurface::Imp::PendingParent);
        update();
    }
    else
    {
        if (imp()->parentToplevel)
            imp()->parentToplevel->imp()->childToplevels.erase(this);

        imp()->parentToplevel.reset();
        MSurface::imp()->flags.add(MSurface::Imp::PendingParent);
        update();
    }

    return true;
}

MToplevel *MToplevel::parentToplevel() const noexcept
{
    return imp()->parentToplevel;
}

bool MToplevel::setForeignParent(const std::string &handle) noexcept
{
    if (handle == imp()->foreignParentHandle)
        return true;

    auto app { MApp::Get() };

    if (!handle.empty() && !app->wl.importer)
        return false;

    // Destroying the import ends the previous relationship (if any)
    imp()->destroyImported();

    if (!handle.empty())
    {
        imp()->foreignParentHandle = handle;
        imp()->imported = zxdg_importer_v2_import_toplevel(app->wl.importer, handle.c_str());
        zxdg_imported_v2_add_listener(imp()->imported, &Imp::importedListener, this);
    }

    MSurface::imp()->flags.add(MSurface::Imp::PendingParent);
    update();
    return true;
}

const std::string &MToplevel::foreignParent() const noexcept
{
    return imp()->foreignParentHandle;
}

const std::unordered_set<CZ::MToplevel *> &MToplevel::childToplevels() const noexcept
{
    return imp()->childToplevels;
}

const std::unordered_set<MPopup *> &MToplevel::childPopups() const noexcept
{
    return imp()->childPopups;
}

void MToplevel::wmCapabilitiesChanged()
{
    onWMCapabilitiesChanged.notify();
}

void MToplevel::decorationModeChanged()
{
    applyDecorationsState();
    onDecorationModeChanged.notify();
}

void MToplevel::windowStateEvent(const CZWindowStateEvent &event)
{
    MSurface::windowStateEvent(event);
    applyDecorationsState();

    // No vibrancy while fullscreen
    if (event.changes.has(CZWinFullscreen))
        MSurface::imp()->updateVibrancyState();

    if (event.changes.has(CZWinActivated))
        updateShadowParams();

    onStatesChanged.notify(event);
    event.accept();
}

void MToplevel::pointerButtonEvent(const CZPointerButtonEvent &event)
{
    if (event.pressed)
        for (auto &popup : childPopups())
            popup->setMapped(false);

    MSurface::pointerButtonEvent(event);
}

bool MToplevel::eventFilter(const CZEvent &event, CZObject &object) noexcept
{
    if (rootNode() == &object)
    {
        if (event.type() == CZEvent::Type::PointerButton)
            imp()->handleRootPointerButtonEvent(static_cast<const CZPointerButtonEvent&>(event));
        else if (event.type() == CZEvent::Type::PointerMove)
            imp()->handleRootPointerMoveEvent(static_cast<const CZPointerMoveEvent&>(event));
    }

   return MSurface::eventFilter(event, object);
}

bool MToplevel::event(const CZEvent &e) noexcept
{
    if (e.type() == CZEvent::Type::Close)
    {
        onBeforeClose.notify((const CZCloseEvent &)e);
        return e.isAccepted();
    }

    return MSurface::event(e);
}

void MToplevel::onUpdate() noexcept
{
    auto &flags = MSurface::imp()->flags;
    using SF = MSurface::Imp::Flags;
    auto &tmpFlags = MSurface::imp()->tmpFlags;
    using STF = MSurface::Imp::TmpFlags;
    auto app { MApp::Get() };

    MSurface::onUpdate();

    if (!flags.has(SF::UserMapped))
    {
        if (flags.has(SF::PendingNullCommit))
            return;

        if (mapped())
            imp()->unmap();

        return;
    }

    if (flags.has(SF::PendingNullCommit))
    {
        if (fullscreen())
            xdg_toplevel_set_fullscreen(imp()->xdgToplevel, nullptr);

        if (maximized())
            xdg_toplevel_set_maximized(imp()->xdgToplevel);

        xdg_toplevel_set_app_id(imp()->xdgToplevel, appId().c_str());
        xdg_toplevel_set_title(imp()->xdgToplevel, imp()->title.c_str());

        // Unmapping resets the toplevel's state in the compositor (sizes included): sent again
        xdg_toplevel_set_min_size(imp()->xdgToplevel, imp()->minSize.fWidth, imp()->minSize.fHeight);
        xdg_toplevel_set_max_size(imp()->xdgToplevel, imp()->maxSize.fWidth, imp()->maxSize.fHeight);

        flags.add(SF::PendingFirstConfigure);
        flags.remove(SF::PendingNullCommit);
        wl_surface_attach(wlSurface(), nullptr, 0, 0);
        wl_surface_commit(wlSurface());
        update();
        return;
    }

    if (flags.has(SF::PendingConfigureAck))
    {
        flags.remove(SF::PendingConfigureAck);
        xdg_surface_ack_configure(imp()->xdgSurface, imp()->configureSerial);
    }

    if (flags.has(SF::PendingFirstConfigure | SF::PendingNullCommit))
        return;

    if (tmpFlags.has(STF::ScaleChanged))
        flags.add(SF::ForceUpdate);

    render();
}

std::vector<std::string> splitString(const std::string& input, size_t chunkSize) {
    std::vector<std::string> chunks;

    for (size_t i = 0; i < input.size(); i += chunkSize) {
        // Create substrings of chunkSize
        chunks.push_back(input.substr(i, chunkSize));
    }

    return chunks;
}

void MToplevel::Imp::windowButtonClicked(AKWindowButton::Type type) noexcept
{
    switch (type)
    {
    case AKWindowButton::Close:
    {
        // Like a close request from the compositor: the app may refuse it (see onBeforeClose)
        CZWeak<MToplevel> ref { &obj };
        const bool accepted { CZCore::Get()->sendEvent(CZCloseEvent(), obj) };

        if (ref && accepted)
            obj.setMapped(false);
        break;
    }
    case AKWindowButton::Minimize:
        obj.setMinimized();
        break;
    case AKWindowButton::Maximize:
        obj.setMaximized(!obj.maximized());
        break;
    case AKWindowButton::Fullscreen:
        obj.setFullscreen(true);
        break;
    case AKWindowButton::UnsetFullscreen:
        obj.setFullscreen(false);
        break;
    }
}

static void FindWindowButtonGroups(AKNode *node, std::vector<AKWindowButtonGroup*> &out) noexcept
{
    if (auto *group { dynamic_cast<AKWindowButtonGroup*>(node) })
        out.push_back(group);

    for (AKNode *child : node->children(true))
        FindWindowButtonGroups(child, out);
}

void MToplevel::Imp::syncWindowButtons() noexcept
{
    std::erase_if(windowButtonGroups, [](const auto &g){ return !g; });

    std::vector<AKWindowButtonGroup*> groups;

    if (AKNode *root { obj.scene().root() })
        FindWindowButtonGroups(root, groups);

    // Not needed while fullscreen or server-side decorated
    const bool shown { obj.decorationMode() == ClientSide && !obj.fullscreen() };

    // What can't be done is gray
    const auto caps { obj.availableCapabilities() };

    for (AKWindowButtonGroup *group : groups)
    {
        group->setVisible(shown);
        group->setAvailableActions(caps.has(MinimizeCap), caps.has(MaximizeCap), caps.has(FullscreenCap));

        if (std::any_of(windowButtonGroups.begin(), windowButtonGroups.end(), [group](const auto &g){ return g == group; }))
            continue;

        windowButtonGroups.emplace_back(group);

        for (AKWindowButton *button : { &group->closeButton, &group->minimizeButton, &group->maximizeButton })
            button->onClick.subscribe(&obj, [this, button]{ windowButtonClicked(button->type()); });
    }
}

void MToplevel::render() noexcept
{
    // Before laying out: groups added or hidden since the last frame
    imp()->syncWindowButtons();
    scene().root()->layout().calculate();

    auto app { MApp::Get() };
    bool overflow { false };
    SkRect bounds;
    innerBounds(&bounds);

    if (bounds.width() > layout().calculatedWidth())
    {
        overflow = true;
        layout().setWidth(bounds.width());
    }

    if (bounds.height() > layout().calculatedHeight())
    {
        overflow = true;
        layout().setHeight(bounds.height());
    }

    if (overflow)
        scene().root()->layout().calculate();

    if (!ShouldUpdate(*this)) return;


    const SkISize newSize { CalculatedSize(*this) };
    bool sizeChanged { MSurface::imp()->resizeBuffer(newSize, states().has(CZWinResizing) ? 512 : 1) };
    const bool fullDamage { sizeChanged };
    const bool repaint { !MSurface::imp()->flags.has(MSurface::Imp::HasBufferAttached) || sizeChanged || target()->isDirty() || target()->bakedNodesScale() != scale() || changes().testAnyOf(CHDecorationMargins)};

    if (sizeChanged)
    {
        xdg_surface_set_window_geometry(
            imp()->xdgSurface,
            layout().calculatedMargin(YGEdgeLeft),
            layout().calculatedMargin(YGEdgeTop),
            layout().calculatedWidth(),
            layout().calculatedHeight());
    }

    if (!repaint)
    {
        imp()->applyPendingParent();
        imp()->applyPendingChildren();
        wl_surface_commit(wlSurface());
        return;
    }

    SkRegion outDamage, outOpaque, outInvisible;
    auto ssImage { MSurface::imp()->swapchain->acquire() };
    PrepareTarget(*this, ssImage.value(), &outDamage, &outOpaque, &outInvisible, fullDamage);

    scene().render(target());

    HandleBackgroundBlur(*this);
    AttachInputRegion(*this);
    AttachOpaqueRegion(*this, outOpaque);
    AttachInvisibleRegion(*this, outInvisible);
    PresentImage(*this, *ssImage, outDamage);

    imp()->applyPendingParent();
    imp()->applyPendingChildren();
}

MToplevel::Imp *MToplevel::imp() const noexcept
{
    return m_imp.get();
}

/* App helpers */

void MToplevel::later(std::function<void()> fn) noexcept
{
    imp()->later.emplace_back(std::move(fn));
    imp()->laterTimer.start(0); // Also from one of them (the timer is running then)
}

void MToplevel::showDialog(std::unique_ptr<MDialog> dialog) noexcept
{
    if (imp()->dialog && dialog)
        imp()->dialog->setMapped(false);

    imp()->dialog = std::move(dialog);

    if (imp()->dialog)
        imp()->dialog->open(*this);
}

MDialog *MToplevel::dialog() const noexcept
{
    return imp()->dialog.get();
}

void MToplevel::tell(const std::string &title, const std::string &message) noexcept
{
    auto d { std::make_unique<MDialog>(title, message) };
    d->addButton("OK", MDialog::Role::Default);
    showDialog(std::move(d));
}

void MToplevel::ask(const std::string &title, const std::string &message, const std::vector<std::string> &buttons,
                    std::function<void(size_t)> then) noexcept
{
    auto d { std::make_unique<MDialog>(title, message) };

    for (size_t i = 0; i < buttons.size(); i++)
    {
        const MDialog::Role role { i == 0 && buttons.size() > 1 ? MDialog::Role::Cancel :
                                   i + 1 == buttons.size() ? MDialog::Role::Default : MDialog::Role::Normal };
        d->addButton(buttons[i], role, [this, then, i]{
            if (then)
                later([then, i]{ then(i); });
            return true;
        });
    }

    showDialog(std::move(d));
}

AKTextInput &MToplevel::prompt(const std::string &title, const std::string &message, const std::string &placeholder, const std::string &text,
                               const std::string &accept, std::function<void(const std::string &)> then) noexcept
{
    auto d { std::make_unique<MDialog>(title, message) };
    MDialog *dialog { d.get() };
    auto &input { d->own(std::make_unique<AKTextInput>(placeholder, &d->content)) };
    input.setText(text);
    input.editor.selectAll();
    d->addButton("Cancel", MDialog::Role::Cancel);
    auto &button { d->addButton(accept, MDialog::Role::Default, [this, &input, then]{
        if (input.text().empty())
            return false;

        later([then, text { input.text() }]{ then(text); });
        return true;
    }) };
    button.setEnabled(!text.empty());
    input.onTextChanged.subscribe(dialog, [&button](const std::string &text){ button.setEnabled(!text.empty()); });
    input.onSubmit.subscribe(dialog, [dialog](const std::string &){ dialog->accept(); });
    input.onCancel.subscribe(dialog, [dialog]{ dialog->reject(); });
    showDialog(std::move(d));
    input.focus();
    return input;
}

void MToplevel::showMenu(const CZPointerButtonEvent &e, std::function<void(MMenu&)> fill) noexcept
{
    std::shared_ptr<CZInputEvent> press { std::static_pointer_cast<CZInputEvent>(e.copy()) };

    later([this, press, fill = std::move(fill), p { AKApp::Get()->pointer().pos() }]{
        if (!imp()->menu)
            imp()->menu = std::make_unique<MMenu>();

        MMenu &menu { *imp()->menu };
        menu.setMapped(false);
        menu.clear();
        fill(menu);
        menu.popupAt(*this, p, press.get());
    });
}

void MToplevel::setKeepsKeyboardFocus(bool keeps) noexcept
{
    imp()->keepsKeyboardFocus = keeps;
}

bool MToplevel::keepsKeyboardFocus() const noexcept
{
    return imp()->keepsKeyboardFocus;
}
