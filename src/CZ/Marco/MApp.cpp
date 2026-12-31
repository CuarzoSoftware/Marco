#include <CZ/Marco/Protocols/SessionLock/ext-session-lock-v1-client.h>
#include <CZ/Marco/Protocols/Wayland/MWlDataDevice.h>
#include <CZ/Marco/Protocols/XdgActivation/xdg-activation-v1-client.h>
#include <CZ/Marco/Protocols/CursorShape/cursor-shape-v1-client.h>
#include <CZ/Marco/Protocols/Wayland/MWlPointer.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/Protocols/Tablet/MTablet.h>
#include <CZ/Marco/MCommands.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Private/MToplevelPrivate.h>
#include <CZ/Marco/Private/MLayerSurfacePrivate.h>
#include <CZ/Marco/Roles/MSubsurface.h>
#include <CZ/Marco/MTheme.h>

#include <CZ/Marco/Protocols/Wayland/MWlRegistry.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Marco/Private/MClipboard.h>
#include <CZ/Marco/Private/MFreezeWatchdog.h>

#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZBus.h>
#include <CZ/Core/Utils/CZProcess.h>
#include <CZ/Core/Events/CZColorSchemeEvent.h>
#include <systemd/sd-bus.h>
#include <CZ/Ream/RCore.h>
#include <CZ/Ream/WL/RWLPlatformHandle.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/Nodes/AKCoreTextEditor.h>
#include <CZ/Marco/Roles/MEmojiPopover.h>
#include <CZ/Marco/Protocols/TextInput/MTextInput.h>
#include <CZ/Marco/Roles/MMenu.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZTime.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>

#include <CZ/AK/Input/AKKeyboard.h>

#include <sys/mman.h>
#include <assert.h>
#include <sys/poll.h>
#include <unistd.h>
#include <CZ/Heaven/Client/HNClient.h>
#include <optional>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace CZ;

// Updating a surface runs app code (e.g. an unmapped popup's onMappedChanged), which may create or
// destroy surfaces: the lists are walked from copies, skipping the ones destroyed meanwhile (a
// destroyed surface swaps the last one into its slot of m_surfaces, a new one may reallocate it)
template<class T>
static std::vector<CZWeak<MSurface>> WeakCopy(const T &surfaces) noexcept
{
    std::vector<CZWeak<MSurface>> copy;
    copy.reserve(surfaces.size());

    for (auto *surface : surfaces)
        copy.emplace_back((MSurface*)surface);

    return copy;
}


std::weak_ptr<MApp> m_app;

// The app id, owned as a name on the session bus (like GApplication does): the dock sees the app
// started even before it shows a window, and the compositor which connection is the app's (e.g. to
// show its menus while another process shows a dialog for it, see Crystals). On cz-core's shared
// connection, Heaven's too. Another instance of the app doesn't get it (only the first one).
static std::shared_ptr<CZBus> s_appIdBus;
static std::string s_ownedAppId;

static void OwnAppId(const std::string &appId) noexcept
{
    if (appId == s_ownedAppId)
        return;

    if (!s_appIdBus)
        s_appIdBus = CZBus::GetOrMakeUser();

    if (!s_appIdBus)
        return;

    if (!s_ownedAppId.empty())
        sd_bus_release_name_async(s_appIdBus->bus(), nullptr, s_ownedAppId.c_str(), nullptr, nullptr);

    s_ownedAppId = appId;

    // Not a valid bus name (e.g. "my-app"): nothing to own
    if (!appId.empty() && sd_bus_request_name_async(s_appIdBus->bus(), nullptr, appId.c_str(), 0, nullptr, nullptr) < 0)
        s_ownedAppId.clear();

    sd_bus_flush(s_appIdBus->bus());
}

// The menu of a right click on text (AKCoreTextEditor::ContextMenuHandler), like macOS's
static void ShowTextMenu(AKCoreTextEditor &editor, const CZPointerButtonEvent &e) noexcept
{
    MSurface *surface { editor.scene() ? editor.scene()->window() : nullptr };

    if (!surface)
        return;

    std::shared_ptr<CZInputEvent> press { std::static_pointer_cast<CZInputEvent>(e.copy()) };

    const auto fill { [target = CZWeak<AKCoreTextEditor>(&editor), press](MMenu &menu){
        if (!target)
            return;

        AKCoreTextEditor &ed { *target };
        const bool selected { ed.hasSelection() && !ed.passwordMode() };
        // Then the text gets the keyboard back (the press in the menu took it)
        const auto act { [target](auto fn){ return [target, fn]{
            if (!target)
                return;

            fn(*target);
            CZTimer::OneShot(0, [target](CZTimer*){ if (target) target->setKeyboardFocus(true); });
        }; } };

        if (ed.editable())
            menu.addAction("Cut", act([press](AKCoreTextEditor &t){ t.cut(*press); }), selected).setShortcut("Ctrl+X");

        menu.addAction("Copy", act([press](AKCoreTextEditor &t){ t.copy(*press); }), selected).setShortcut("Ctrl+C");

        if (ed.editable())
            menu.addAction("Paste", act([](AKCoreTextEditor &t){ t.paste(); }), AKApp::Get()->clipboard() != nullptr).setShortcut("Ctrl+V");

        menu.addDivider();
        menu.addAction("Select All", act([](AKCoreTextEditor &t){ t.selectAll(); }), !ed.text().empty()).setShortcut("Ctrl+A");
    } };

    // Windows have one (opened once the press reached them); popups and panels, this one
    if (auto *toplevel { dynamic_cast<MToplevel*>(surface) })
        return toplevel->showMenu(e, fill);

    static MMenu *menu { nullptr }; // Never destroyed: a static's destructor would run after the MApp's
    CZTimer::OneShot(0, [s = CZWeak<MSurface>(surface), press, fill, p { AKApp::Get()->pointer().pos() }](CZTimer*){
        if (!s)
            return;

        if (!menu)
            menu = new MMenu();

        menu->setMapped(false);
        menu->clear();
        fill(*menu);
        menu->popupAt(*s, p, press.get());
    });
}

std::shared_ptr<MApp> MApp::Make(const MOptions &options) noexcept
{
    if (auto app = m_app.lock())
        return app;

    // The token this process was launched with is for it, not for what it launches (see
    // MAppRequest::send(), called before)
    unsetenv("XDG_ACTIVATION_TOKEN");
    unsetenv("DESKTOP_STARTUP_ID");

    auto app { std::shared_ptr<MApp>(new MApp(options)) };
    m_app = app;

    if (!app->init())
    {
        MLog(CZFatal, CZLN, "Failed to create MApp");
        return {};
    }

    AKCoreTextEditor::ContextMenuHandler = ShowTextMenu;
    AKCoreTextEditor::EmojiPickerHandler = [](AKCoreTextEditor &editor){ MEmojiPopover::Shared().show(editor); };
    OwnAppId(app->appId());
    app->onAppIdChanged.subscribe(app.get(), []{
        if (auto app { MApp::Get() })
            OwnAppId(app->appId());
    });

    return app;
}

std::shared_ptr<MApp> MApp::Get() noexcept
{
    return m_app.lock();
}

namespace
{
    using ActivationTokenCallback = std::function<void(const std::string &)>;

    void ActivationTokenDone(void *data, xdg_activation_token_v1 *token, const char *string)
    {
        const std::unique_ptr<ActivationTokenCallback> done { static_cast<ActivationTokenCallback*>(data) };
        xdg_activation_token_v1_destroy(token);

        // Louvre answers the requests it refuses with this placeholder
        const bool valid { string && strcmp(string, "INVALID_TOKEN") != 0 };
        MLog(CZDebug, CZLN, "Activation token {}", valid ? "granted" : "refused");
        (*done)(valid ? string : "");
    }

    const xdg_activation_token_v1_listener ActivationTokenListener { ActivationTokenDone };
}

void MApp::requestActivationToken(std::function<void(const std::string &)> done, const std::string &appId) noexcept
{
    if (!done)
        return;

    if (!wl.activation || !wl.seat)
        return done({});

    auto *token { xdg_activation_v1_get_activation_token(wl.activation) };
    xdg_activation_token_v1_add_listener(token, &ActivationTokenListener, new ActivationTokenCallback(std::move(done)));

    // The user's latest action (a click, a tap or a key) is the trigger: the compositor checks it went to us
    const CZInputEvent &input { AKApp::Get()->latestInput() };

    if (input.serial != 0)
        xdg_activation_token_v1_set_serial(token, input.serial, wl.seat);

    if (!appId.empty())
        xdg_activation_token_v1_set_app_id(token, appId.c_str());

    // The surface asking, the one that got it: some compositors refuse it unless it has the focus
    const AKScene *focus { input.isKeyboardEvent() ? AKApp::Get()->keyboard().focus() : AKApp::Get()->pointer().focus() };
    wl_surface *from { nullptr };

    for (MSurface *surface : surfaces())
        if (surface->mapped() && surface->wlSurface() && (!from || &surface->scene() == focus))
            from = surface->wlSurface();

    if (from)
        xdg_activation_token_v1_set_surface(token, from);

    xdg_activation_token_v1_commit(token);
}

void MApp::launch(std::vector<std::string> argv, std::vector<std::string> env) noexcept
{
    requestActivationToken([argv = std::move(argv), env = std::move(env)](const std::string &token) mutable {
        if (!token.empty())
            env.emplace_back("XDG_ACTIVATION_TOKEN=" + token);

        CZProcess::SpawnDetached(std::move(argv), std::move(env));
    });
}

/// Made the first time it's opened
static std::unique_ptr<MAboutWindow> s_about;

int MApp::run() noexcept
{
    while (running())
        dispatch(-1);

    // Its window needs the app: in the destructor it's too late, Get() already returns nullptr
    s_about.reset();
    return m_exitCode;
}

void MApp::exit(int code) noexcept
{
    m_exitCode = code;
    m_running = false;
    update(); // Wake the loop if it's waiting
}

/// The connection is gone (the compositor quit, or closed it after a protocol error): the app
/// can't go on. Said plainly (always, whatever the log level), since nothing else tells why the app
/// went away, and not left spinning on a hung up fd.
[[noreturn]] static void ConnectionLost(wl_display *display) noexcept
{
    const int error { wl_display_get_error(display) };

    if (error == EPROTO)
    {
        const wl_interface *interface {};
        UInt32 id { 0 };
        const UInt32 code { wl_display_get_protocol_error(display, &interface, &id) };
        fprintf(stderr, "Marco: Wayland protocol error %u on %s#%u, exiting\n", code, interface ? interface->name : "unknown", id);
    }
    else
        fprintf(stderr, "Marco: lost the Wayland connection (%s), exiting\n", error ? strerror(error) : "closed");

    _exit(1);
}

int MApp::dispatch(int timeoutMs) noexcept
{
    if (!m_running)
        return 0;

    // Events for the main queue the GL driver read off the socket: the fd won't wake the loop for
    // them. Until there are none (drawing may read more), and then no other thread can read the
    // socket while this one waits (prepare_read): the driver's threads do, and one of them taking
    // what came for the main queue left the loop asleep until the next event.
    bool reading { false };

    while (wl.display && m_running)
    {
        if (wl_display_prepare_read(wl.display) == 0)
        {
            reading = true;
            break;
        }

        if (wl_display_dispatch_pending(wl.display) < 0)
            ConnectionLost(wl.display);

        updateSurfaces();
        MWlPointer::SetCursorFromFocus();
    }

    if (reading)
        wl_display_flush(wl.display);

    pollfd pollfd {
        .fd = m_core->fd(),
        .events = POLLIN,
        .revents = 0
    };

    const int ret { poll(&pollfd, 1, timeoutMs) };

    if (reading)
    {
        struct pollfd socket { .fd = wl_display_get_fd(wl.display), .events = POLLIN, .revents = 0 };

        if (ret == 1 && poll(&socket, 1, 0) > 0 && (socket.revents & POLLIN))
        {
            if (wl_display_read_events(wl.display) < 0)
                ConnectionLost(wl.display);
        }
        else
            wl_display_cancel_read(wl.display); // Hung up: told by the fd's callback (see init())
    }

    if (ret == 1)
    {
        MFreezeWatchdog::Busy();

        if (wl.display && wl_display_dispatch_pending(wl.display) < 0)
            ConnectionLost(wl.display);

        m_core->dispatch(0);
        updateSurfaces();
        MWlPointer::SetCursorFromFocus();
        MFreezeWatchdog::Idle();
    }

    return ret;
}

void MApp::update() noexcept
{
    m_core->unlockLoop();
}

bool MApp::init() noexcept
{
    MFreezeWatchdog::Init();
    m_core = CZCore::GetOrMake();

    if (!m_core)
    {
        MLog(CZFatal, CZLN, "Failed to create CZCore");
        return false;
    }

    // Stepped by syncAnimations() instead, when frames are due
    m_core->setAnimationInterval(0);
    m_animationsFallback = std::make_unique<CZTimer>([this](CZTimer*){
        m_frameDone = true;
        update();
    });

    wl.display = wl_display_connect(NULL);

    if (!wl.display)
    {
        MLog(CZFatal, CZLN, "wl_display_connect failed");
        return false;
    }

    RCore::Options options {};
    options.platformHandle = RWLPlatformHandle::Make(wl.display, CZOwn::Own);
    m_ream = RCore::Make(options);

    if (!m_ream)
    {
        MLog(CZFatal, CZLN, "Failed to create RCore");
        return false;
    }

    m_kay = AKApp::GetOrMake();

    if (!m_kay)
    {
        MLog(CZFatal, CZLN, "Failed to create AKApp");
        return false;
    }

    CZ::setTheme(new MTheme());

    m_source = CZEventSource::Make(wl_display_get_fd(wl.display), POLLIN, CZOwn::Borrow, [this](auto, auto, auto) {
        const auto lost = [this]{ ConnectionLost(wl.display); };

        // Never blocks. wl_display_dispatch() would: the GL driver reads the socket too (for its
        // own queue, while swapping buffers), so what made the fd readable may already be gone,
        // and it would wait in poll() for the compositor's next event, with no timer firing
        // meanwhile (the UI froze until the pointer moved).
        while (wl_display_prepare_read(wl.display) != 0)
            if (wl_display_dispatch_pending(wl.display) < 0)
                lost();

        wl_display_flush(wl.display);
        pollfd fd { .fd = wl_display_get_fd(wl.display), .events = POLLIN, .revents = 0 };

        if (poll(&fd, 1, 0) > 0 && (fd.revents & POLLIN))
        {
            if (wl_display_read_events(wl.display) < 0)
                lost();
        }
        else
        {
            wl_display_cancel_read(wl.display);

            if (fd.revents & (POLLHUP | POLLERR))
                lost();
        }

        if (wl_display_dispatch_pending(wl.display) < 0)
            lost();

        updateSurfaces();
    });

    wl.registry.set(wl_display_get_registry(wl.display));
    wl_registry_add_listener(wl.registry, &MWlRegistry::Listener, &wl);
    usleep(10000);
    wl_display_roundtrip(wl.display);
    wl_display_roundtrip(wl.display);
    wl_display_roundtrip(wl.display);

    if (!wl.shm)
    {
        MLog(CZFatal, CZLN, "wl_shm not supported by the compositor");
        return false;
    }

    if (!wl.compositor)
    {
        MLog(CZFatal, CZLN, "wl_compositor not supported by the compositor");
        return false;
    }

    if (!wl.seat)
    {
        MLog(CZFatal, CZLN, "wl_seat not supported by the compositor");
        return false;
    }

    if (!wl.pointer)
    {
        MLog(CZFatal, CZLN, "wl_pointer not supported by the compositor");
        return false;
    }

    if (!wl.cursorShapeManager)
    {
        MLog(CZFatal, CZLN, "wp_cursor_shape_v1 not supported by the compositor");
        return false;
    }

    wl.cursorShapePointer.set(wp_cursor_shape_manager_v1_get_pointer(wl.cursorShapeManager, wl.pointer));

    // Drag & drop (optional)
    if (wl.dataDeviceManager && wl.seat)
    {
        wl.dataDevice.set(wl_data_device_manager_get_data_device(wl.dataDeviceManager, wl.seat));
        wl_data_device_add_listener(wl.dataDevice, &MWlDataDevice::Listener, nullptr);

        // Copy & paste in Kay's text nodes
        m_kay->setClipboard(std::make_shared<MClipboard>());
    }

    if (!wl.xdgWmBase)
    {
        MLog(CZFatal, CZLN, "xdg_wm_base not supported by the compositor");
        return false;
    }

    if (!wl.viewporter)
    {
        MLog(CZFatal, CZLN, "wp_viewporter not supported by the compositor");
        return false;
    }

    m_running = true;
    initColorScheme();
    return true;
}

// The bar's connection and the About window (see heaven() and setAbout())
static std::shared_ptr<HNClientAPI::HNClient> s_heaven;
static bool s_heavenTried { false };
static std::optional<MAboutWindow::Info> s_aboutInfo;
static std::function<void()> s_quit;

MApp::~MApp() noexcept
{
    s_about.reset();
    s_quit = {};
    setRequestHandler({});
    s_heaven.reset();
}

std::shared_ptr<HNClientAPI::HNClient> MApp::heaven() noexcept
{
    if (s_heavenTried)
        return s_heaven;

    s_heavenTried = true;
    s_heaven = HNClientAPI::HNClient::GetOrMake();

    if (!s_heaven)
        return {};

    if (s_aboutInfo)
        s_heaven->setName(s_aboutInfo->name);

    // How the bar knows which windows are the app's
    s_heaven->setPrivateHandle(privateHandle());
    onPrivateHandleChanged.subscribe(this, [this]{
        s_heaven->setPrivateHandle(privateHandle());
        s_heaven->commit();
    });

    s_heaven->onAbout.subscribe(this, [this]{
        // Not another app's (see MCommands::setApp())
        const MCommands *shown { MCommands::Active() };

        if (s_aboutInfo && (!shown || shown->m_appName.empty() || shown->m_appName == s_aboutInfo->name))
            showAbout(s_heaven->activationToken());
    });
    s_heaven->onQuit.subscribe(this, [this]{ quit(); });
    s_heaven->commit();
    return s_heaven;
}

void MApp::setAbout(const MAboutWindow::Info &info) noexcept
{
    s_aboutInfo = info;
    s_about.reset();

    if (s_heaven)
    {
        s_heaven->setName(info.name);
        s_heaven->commit();
    }
}

void MApp::quit() noexcept
{
    if (const MCommands *shown { MCommands::Active() }; shown && shown->m_quit)
    {
        const auto quit { shown->m_quit }; // Copied: it may destroy them
        quit();
        return;
    }

    if (s_quit)
    {
        const auto quit { s_quit }; // Copied: it may replace itself
        quit();
        return;
    }

    exit();
}

void MApp::setQuitHandler(std::function<void()> handler) noexcept
{
    s_quit = std::move(handler);
}

void MApp::showAbout(const std::string &activationToken) noexcept
{
    if (!s_aboutInfo)
        return;

    if (!s_about)
        s_about = std::make_unique<MAboutWindow>(*s_aboutInfo);

    s_about->open(activationToken);
}

bool MApp::setCursorImage(const SkPixmap &pixels, SkIPoint hotspot, Int32 scale) noexcept
{
    if (!wl.shm || !wl.compositor || pixels.width() <= 0 || pixels.height() <= 0 || !pixels.addr())
        return false;

    scale = std::max(scale, 1);

    // A new buffer for each image: the compositor may still be using the previous one
    const int width { pixels.width() }, height { pixels.height() };
    const size_t stride { size_t(width) * 4 }, size { stride * size_t(height) };
    const int fd { memfd_create("marco-cursor", MFD_CLOEXEC) };

    if (fd < 0)
        return false;

    void *data { MAP_FAILED };

    if (ftruncate(fd, off_t(size)) < 0 || (data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)) == MAP_FAILED)
    {
        close(fd);
        return false;
    }

    // WL_SHM_FORMAT_ARGB8888 is BGRA in memory, premultiplied
    const SkImageInfo info { SkImageInfo::Make(width, height, kBGRA_8888_SkColorType, kPremul_SkAlphaType) };
    const bool read { pixels.readPixels(info, data, stride) };
    munmap(data, size);

    if (!read)
    {
        close(fd);
        return false;
    }

    auto *pool { wl_shm_create_pool(wl.shm, fd, Int32(size)) };
    auto *buffer { wl_shm_pool_create_buffer(pool, 0, width, height, Int32(stride), WL_SHM_FORMAT_ARGB8888) };
    wl_shm_pool_destroy(pool);
    close(fd);

    if (!buffer)
        return false;

    auto *previous { m_cursorBuffer };
    m_cursorBuffer = buffer;
    m_cursorHotspot = hotspot;
    m_cursorScale = scale;

    if (++m_cursorImageCount == 0)
        m_cursorImageCount = 1;

    m_cursorImage = m_cursorImageCount;
    MWlPointer::SetCursorFromFocus();

    // Not the one shown anymore
    if (previous)
        wl_buffer_destroy(previous);

    return true;
}

void MApp::clearCursorImage() noexcept
{
    if (!m_cursorImage)
        return;

    m_cursorImage = 0;
    MWlPointer::SetCursorFromFocus();
}

MSessionLockManager *MApp::sessionLockManager() noexcept
{
    if (m_sessionLockManager)
        return m_sessionLockManager.get();

    if (!m_sessionLockGlobalName || !wl.registry)
        return nullptr;

    auto *manager { static_cast<ext_session_lock_manager_v1*>(wl_registry_bind(wl.registry, m_sessionLockGlobalName,
        &ext_session_lock_manager_v1_interface, std::min(m_sessionLockGlobalVersion, UInt32(ext_session_lock_manager_v1_interface.version)))) };

    if (!manager)
        return nullptr;

    m_sessionLockManager.reset(new MSessionLockManager(manager));
    return m_sessionLockManager.get();
}

void MApp::initColorScheme() noexcept
{
    // The desktop's light/dark preference (see CZColorSchemeMonitor)
    m_colorSchemeMonitor = CZColorSchemeMonitor::GetOrMake();

    if (!m_colorSchemeMonitor)
        return;

    m_colorSchemeMonitor->onChanged.subscribe(this, [this](CZColorScheme scheme){ setColorScheme(scheme); });

    if (m_colorSchemeMonitor->known())
        setColorScheme(m_colorSchemeMonitor->colorScheme());
}

void MApp::setColorScheme(CZColorScheme scheme) noexcept
{
    if (scheme == CZColorScheme::Unknown)
        scheme = CZColorScheme::Light;

    if (m_colorScheme == scheme)
        return;

    m_colorScheme = scheme;

    // Every surface's whole tree (new nodes adopt their parent's scheme, see AKNode::setColorScheme()).
    const CZColorSchemeEvent event { scheme };

    for (auto &surface : WeakCopy(m_surfaces))
        if (surface)
            CZCore::Get()->sendEvent(event, surface->scene());

    onColorSchemeChanged.notify(scheme);
}

void MApp::updateSurfaces()
{
    // Before drawing: e.g. nodes just added still have to be told the color scheme, and would show
    // the wrong colors for a frame
    m_core->dispatchPostedEvents();

    syncAnimations();

    for (auto &surf : WeakCopy(m_surfaces))
    {
        if (!surf || surf->role() == MSurface::Role::SubSurface || surf->role() == MSurface::Role::Popup)
            continue;

        updateSurface(surf);
    }

    MTextInput::Sync(); // The caret is where it's drawn now
    wl_display_flush(wl.display);
}

void MApp::syncAnimations() noexcept
{
    /* With CZCore's fixed timer the values drawn were sampled at any point of the 8 ms before the
     * frame (and at 120 Hz some frames got no new value at all): motion went in uneven steps. Here
     * they are stepped when a surface is told a frame is due, right before it draws. */
    constexpr UInt32 IdleMs { 8 };      // No surface waiting for a frame: CZCore's own interval
    constexpr UInt32 StalledMs { 32 };  // Frames not coming (e.g. hidden windows): still finish
    constexpr UInt32 LateMs { 100 };    // A callback sent longer ago isn't expected soon (occluded)

    if (!m_core->hasRunningAnimations())
    {
        m_frameDone = false;
        m_animationsFallback->stop();
        return;
    }

    const UInt32 now { CZTime::Ms() };
    bool waiting { false };

    for (MSurface *surface : m_surfaces)
        if (surface->mapped() && surface->wlCallback() && now - surface->imp()->callbackSendMs < LateMs)
        {
            waiting = true;
            break;
        }

    if (m_frameDone || (!waiting && now - m_animationsMs >= IdleMs))
    {
        m_frameDone = false;
        m_animationsMs = now;
        m_core->updateAnimations();

        if (!m_core->hasRunningAnimations())
        {
            m_animationsFallback->stop();
            return;
        }
    }

    const UInt32 elapsed { CZTime::Ms() - m_animationsMs };
    const UInt32 interval { waiting ? StalledMs : IdleMs };
    m_animationsFallback->start(elapsed < interval ? interval - elapsed : 1);
}

void MApp::updateSurface(MSurface *surface)
{
    CZWeak<MSurface> surf { surface };

    // First handle child subsurfaces
    for (auto &subSurf : WeakCopy(surf->subSurfaces()))
        if (subSurf)
            updateSurface(subSurf);

    if (!surf)
        return;

    // Then the surface itself
    if (surf->imp()->flags.has(MSurface::Imp::PendingUpdate))
    {
        if (!surf->wlCallback())
            surf->imp()->flags.remove(MSurface::Imp::PendingUpdate);
        surf->onUpdate();

        if (!surf)
            return;

        surf->imp()->tmpFlags.set(0);
    }

    // Finally child popups if any
    std::unordered_set<MPopup*> *childPopups { nullptr };

    switch (surf->role())
    {
    case MSurface::Role::Popup:
        childPopups = &((MPopup*)surf.get())->imp()->childPopups;
        break;
    case MSurface::Role::Toplevel:
        childPopups = &((MToplevel*)surf.get())->imp()->childPopups;
        break;
    case MSurface::Role::LayerSurface:
        childPopups = &((MLayerSurface*)surf.get())->imp()->childPopups;
        break;
    default:
        break;
    }

    if (childPopups)
        for (auto &child : WeakCopy(*childPopups))
            if (child)
                updateSurface(child);
}

void MApp::PlayInterfaceSound(const std::string &name) noexcept
{
    // Kept: the connection closes with its last reference
    static std::shared_ptr<CZBus> bus { CZBus::GetOrMakeUser() };

    if (!bus || name.empty())
        return;

    sd_bus_message *call {};
    int r { sd_bus_message_new_method_call(bus->bus(), &call, "org.cuarzo.Crystals", "/org/cuarzo/Crystals",
                                           "org.cuarzo.Crystals", "PlayInterfaceSound") };

    if (r >= 0)
        r = sd_bus_message_set_auto_start(call, false); // Not without Crystals

    if (r >= 0)
        r = sd_bus_message_append(call, "s", name.c_str());

    if (r >= 0)
        r = sd_bus_call_async(bus->bus(), nullptr, call, nullptr, nullptr, 0);

    if (call)
        sd_bus_message_unref(call);

    if (r >= 0)
        sd_bus_flush(bus->bus());
}

const std::vector<std::shared_ptr<CZInputDevice>> &MApp::tabletDevices() const noexcept
{
    return MTablet::Devices();
}
