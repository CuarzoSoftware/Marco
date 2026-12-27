#ifndef MAPPLICATION_H
#define MAPPLICATION_H

#include <CZ/Marco/MProxy.h>
#include <functional>
#include <CZ/Marco/Roles/MAboutWindow.h>
#include <CZ/Marco/MScreen.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/Events/CZPointerScrollEvent.h>
#include <CZ/Marco/Extensions/MForeignToplevelManager.h>
#include <CZ/Marco/Extensions/MSessionLockManager.h>
#include <CZ/Marco/Extensions/MOutputManager.h>
#include <CZ/Core/CZColorScheme.h>
#include <CZ/Core/CZColorSchemeMonitor.h>
#include <CZ/skia/core/SkPixmap.h>
#include <CZ/skia/core/SkPoint.h>


namespace CZ
{
    /**
     * @brief Optional protocol extensions MApp can enable (see MOptions::extensions).
     */
    enum MExtension
    {
        /// Binds wlr-foreign-toplevel-management (and ext-foreign-toplevel-list / image capture) to list and control other clients' windows, see MApp::ext and MForeignToplevelManager.
        MForeignToplevelManagerExt = 1 << 0,

        /// Binds wlr-output-management to list the outputs (enabled or not) and change how they're set up, see MApp::ext and MOutputManager.
        MOutputManagerExt = 1 << 1
    };

    /**
     * @brief Options passed to MApp::Make().
     */
    struct MOptions
    {
        CZBitset<MExtension> extensions; ///< Optional extensions to enable (none by default).
    };
};

/**
 * @brief The Marco application: connects to the %Wayland compositor and runs the event loop.
 *
 * There is a single instance, created with Make() and retrieved anywhere with Get(). Make() sets
 * up everything a Kay app needs on %Wayland: the CZCore event loop, the Ream graphics core (on the
 * %Wayland display), the AKApp (Kay) instance and the default MTheme. It then connects to the
 * compositor and binds its globals (see wl); it fails if a required one (wl_compositor, wl_shm,
 * wl_seat with a pointer, xdg_wm_base, wp_viewporter, cursor-shape-v1) is missing.
 *
 * After creating the app, create surfaces (MToplevel, MLayerSurface, ...) with their Kay node
 * trees and call run():
 *
 * @code
 * #include <CZ/Marco/MApp.h>
 * #include <CZ/Marco/Roles/MToplevel.h>
 *
 * using namespace CZ;
 *
 * int main()
 * {
 *     auto app { MApp::Make() };
 *     app->setAppId("org.example.hello");
 *
 *     MToplevel window;
 *     window.setTitle("Hello");
 *     window.setMapped(true);
 *     return app->run();
 * }
 * @endcode
 *
 * It also exposes the compositor's screens (screens(), onScreenPlugged), the system color scheme
 * (colorScheme()) and optional extensions (ext, sessionLockManager()).
 */
class CZ::MApp : public AKObject
{
public:
    /**
     * @brief The %Wayland display and the globals bound by the app.
     *
     * Optional globals are `nullptr` when the compositor doesn't advertise them (or, for extension
     * globals, when the extension wasn't requested in MOptions).
     */
    struct Wayland
    {
        wl_display *display; ///< The connection to the compositor.
        MProxy<wl_registry> registry; ///< The global registry.
        MProxy<wl_shm> shm; ///< wl_shm (required).
        MProxy<wl_compositor> compositor; ///< wl_compositor (required).
        MProxy<wl_subcompositor> subCompositor; ///< wl_subcompositor (for MSubsurface).
        MProxy<xdg_wm_base> xdgWmBase; ///< xdg_wm_base (required).
        MProxy<zxdg_decoration_manager_v1> xdgDecorationManager; ///< xdg-decoration (server-side decorations).
        MProxy<wl_seat> seat; ///< wl_seat (required).
        MProxy<wl_data_device_manager> dataDeviceManager; ///< wl_data_device_manager (drag & drop, clipboard).
        MProxy<wl_data_device> dataDevice; ///< The seat's data device (if dataDeviceManager is available).
        MProxy<wl_pointer> pointer; ///< The seat's pointer (required).
        MProxy<wl_keyboard> keyboard; ///< The seat's keyboard.
        MProxy<wp_viewporter> viewporter; ///< wp_viewporter (required).
        MProxy<zwlr_layer_shell_v1> layerShell; ///< wlr-layer-shell (for MLayerSurface).
        MProxy<zwlr_foreign_toplevel_manager_v1> foreignToplevelManager; ///< wlr-foreign-toplevel-management (MForeignToplevelManagerExt).
        MProxy<zwlr_output_manager_v1> outputManager; ///< wlr-output-management (MOutputManagerExt).
        MProxy<zxdg_output_manager_v1> xdgOutputManager; ///< xdg-output (the screens' logical size, see MScreen::logicalSize()).
        MProxy<lvr_background_blur_manager> backgroundBlurManager; ///< Louvre's background blur.
        MProxy<lvr_svg_path_manager> svgPathManager; ///< Louvre's SVG paths (background blur masks).
        MProxy<lvr_invisible_region_manager> invisibleRegionManager; ///< Louvre's invisible regions.
        MProxy<lvr_private_handle_manager> privateHandleManager; ///< Louvre's private handle (see privateHandle()).
        MProxy<ext_image_copy_capture_manager_v1> imageCopyCaptureManager; ///< ext-image-copy-capture (MForeignToplevel::captureImage()).
        MProxy<ext_foreign_toplevel_list_v1> foreignToplevelList; ///< ext-foreign-toplevel-list (MForeignToplevelManagerExt).
        MProxy<ext_foreign_toplevel_image_capture_source_manager_v1> toplevelCaptureSourceManager; ///< ext-image-capture-source for toplevels (MForeignToplevelManagerExt).
        MProxy<wp_cursor_shape_manager_v1> cursorShapeManager; ///< cursor-shape-v1 (required).
        MProxy<wp_cursor_shape_device_v1> cursorShapePointer; ///< The cursor shape device of pointer.
        MProxy<zwp_tablet_manager_v2> tabletManager; ///< tablet-v2 (graphics tablets, see AKTablet).
        MProxy<zwp_tablet_seat_v2> tabletSeat; ///< The seat's tablets (if tabletManager is available).
        MProxy<xdg_activation_v1> activation; ///< xdg-activation (MToplevel::activate(), requestActivationToken()).
        MProxy<zxdg_importer_v2> importer; ///< xdg-foreign v2 (MToplevel::setForeignParent()).
    };

    /**
     * @brief Background blur masks supported by the compositor (lvr-background-blur), see maskingCapabilities().
     */
    enum MaskingCapabilities : UInt32
    {
        NoMaskCap       = 0U, ///< Only a blur region.
        RoundRectCap    = 1U, ///< Rounded rectangle masks.
        SVGPathCap      = 2U  ///< SVG path masks.
    };

    /**
     * @brief Creates the app (or returns the existing one) and connects to the compositor.
     *
     * @return The app, or `nullptr` if initialization failed (e.g. no compositor or a required
     *         global is missing).
     */
    static std::shared_ptr<MApp> Make(const MOptions &options = {}) noexcept;

    /** @brief The app created with Make(), or `nullptr`. */
    static std::shared_ptr<MApp> Get() noexcept;

    /** @brief Runs the event loop, dispatching events while running(). Returns the exit() code (0 by default). */
    int run() noexcept;

    /**
     * @brief Stops the event loop: run() returns @p code once the current dispatch ends.
     *
     * E.g. when the app's last window is closed. dispatch() does nothing afterwards.
     */
    void exit(int code = 0) noexcept;

    /** @brief Whether the app was initialized and its loop can be dispatched. */
    bool running() const noexcept { return m_running; }

    /**
     * @brief Waits up to @p timeoutMs for events (-1 blocks) and dispatches them, then updates the surfaces.
     *
     * For integrating the app into a custom loop instead of run().
     *
     * @return The result of `poll()`: 1 if events were dispatched, 0 on timeout (or if not running()), -1 on error.
     */
    int dispatch(int timeoutMs) noexcept;

    /** @brief Wakes the event loop if it is waiting (see CZCore::unlockLoop()). */
    void update() noexcept;

    /** @brief The current theme (an MTheme by default). */
    static MTheme *theme() noexcept { return (MTheme*)CZ::theme(); }

    /** @brief All surfaces created by the app (any role). */
    const std::vector<MSurface*> &surfaces() const noexcept { return m_surfaces; }

    /** @brief The compositor's screens (wl_output), see onScreenPlugged and onScreenUnplugged. */
    const std::vector<MScreen*> &screens() const noexcept { return m_screens; }

    /**
     * @brief The graphics tablets plugged in, and their pads: CZInputDevice::caps tells them apart.
     *
     * Known shortly after the app starts, see onTabletDevicesChanged. For what they do see AKTablet.
     */
    const std::vector<std::shared_ptr<CZInputDevice>> &tabletDevices() const noexcept;

    /** @brief Background blur masks supported by the compositor (NoMaskCap if unknown). */
    CZBitset<MaskingCapabilities> maskingCapabilities() const noexcept { return m_maskingcaps; }

    /**
     * @brief The app ID (e.g. `org.example.app`), sent to the compositor for every MToplevel.
     *
     * It's also owned as a name on the session bus (by the first instance of the app, like
     * GApplication does), on cz-core's shared connection (CZBus::GetOrMakeUser()): e.g. the dock
     * knows the app started before it shows a window.
     */
    const std::string &appId() const noexcept { return m_appId; }

    /** @brief Sets the app ID, updating existing toplevels (notifies onAppIdChanged). */
    void setAppId(const std::string &appId)
    {
        if (m_appId == appId)
            return;

        m_appId = appId;
        onAppIdChanged.notify();
    }

    /**
     * @brief The private handle sent by the compositor (lvr-private-handle), empty until received.
     *
     * An opaque, unguessable identifier the compositor assigns to this client, used to identify
     * it through other IPC mechanisms (e.g. D-Bus). See onPrivateHandleChanged.
     */
    const std::string &privateHandle() const noexcept { return m_privateHandle; }

    /**
     * @brief The system color scheme, applied to every surface (and its nodes).
     *
     * Follows the desktop's preference (the XDG desktop portal's `org.freedesktop.appearance`
     * `color-scheme` setting, e.g. GNOME's `org.gnome.desktop.interface color-scheme`), Light if
     * unavailable. Changes are applied live and notified through onColorSchemeChanged.
     */
    CZColorScheme colorScheme() const noexcept { return m_colorScheme; }

    /// Applies @p scheme to every surface (overridden by the desktop's preference when it changes).
    void setColorScheme(CZColorScheme scheme) noexcept;

    /** @brief Emitted when colorScheme() changes. */
    CZSignal<CZColorScheme> onColorSchemeChanged;

    /**
     * @brief Shows an image as the cursor (the pointer's or the pen's), instead of the shape of the node under it
     *        (see AKNode::setCursor()), until clearCursorImage().
     *
     * For cursors the standard shapes (CZCursorShape) don't have. Meant to be set while the pointer
     * is over the node it belongs to, or while dragging from it, and cleared after.
     *
     * @param pixels  The image, in any color type Skia can read. It's copied.
     * @param hotspot The point of the image that's at the pointer's position, in logical pixels
     *                (pixels of the image divided by @p scale).
     * @param scale   Pixels of the image per logical pixel (e.g. 2 for an image drawn for HiDPI).
     * @return `false` if the image is empty or the buffer couldn't be created (the cursor is left as it was).
     */
    bool setCursorImage(const SkPixmap &pixels, SkIPoint hotspot, Int32 scale = 1) noexcept;

    /** @brief Back to the shape of the node under the pointer. */
    void clearCursorImage() noexcept;

    /** @brief Whether a cursor image is set (see setCursorImage()). */
    bool hasCursorImage() const noexcept { return m_cursorImage != 0; }

    /**
     * @brief The session lock manager (ext-session-lock-v1), see MSessionLockManager.
     *
     * Created (the global bound) on the first call. nullptr if the compositor doesn't advertise the
     * protocol to this client (it may restrict it to privileged clients).
     */
    MSessionLockManager *sessionLockManager() noexcept;


    /** @brief The %Wayland display and bound globals. */
    Wayland wl {};

    /** @brief Optional extensions (enabled through MOptions::extensions). */
    struct
    {
        MForeignToplevelManager foreignToplevelManager; ///< Other clients' windows (MForeignToplevelManagerExt).
        MOutputManager outputManager; ///< The outputs and their setup (MOutputManagerExt).
    } ext;

    /** @brief Emitted when a screen is added (after its properties are known). */
    CZSignal<MScreen&> onScreenPlugged;

    /** @brief Emitted when a screen is removed, before it is destroyed. */
    CZSignal<MScreen&> onScreenUnplugged;

    /** @brief Emitted when tabletDevices() changes. */
    CZSignal<> onTabletDevicesChanged;

    /** @brief Emitted when appId() changes. */
    CZSignal<> onAppIdChanged;

    /** @brief Emitted when privateHandle() is received. */
    CZSignal<> onPrivateHandleChanged;

    /**
     * @brief The desktop's menu bar (Heaven), connected on the first call. nullptr: there's none.
     *
     * The bar is told which windows are the app's (privateHandle()) and its "Quit" item calls
     * exit() (see setQuitHandler()). Its name is the About window's (see setAbout()), else set it with HNClient::setName().
     * The menus themselves are made by MCommands.
     */
    std::shared_ptr<HNClientAPI::HNClient> heaven() noexcept;

    /**
     * @brief What the "About" item of the bar's app menu shows: an MAboutWindow with @p info
     *        (made when it's first opened). Also names the app in the bar.
     */
    void setAbout(const MAboutWindow::Info &info) noexcept;

    /**
     * @brief What the "Quit" item of the bar's app menu does, instead of exit(): e.g. asking to save
     *        the open documents first.
     */
    void setQuitHandler(std::function<void()> handler) noexcept;

    /**
     * @brief Quits as the user asked to (the bar's "Quit" item, Ctrl+Q): the shown window's
     *        MCommands::setQuit(), else setQuitHandler()'s (e.g. asking to save first), else exit().
     */
    void quit() noexcept;

    /**
     * @brief What the app does when it's asked to by others, e.g. when it's launched again while
     *        it's running (see MAppRequest, with an example).
     *
     * Call it after setAppId(), which it's known by on the session bus. Runs from the event loop.
     */
    void setRequestHandler(std::function<void(const MAppRequest &request)> handler) noexcept;

    /**
     * @brief Asks the compositor for a token that lets another app take the focus, because of the
     *        user's latest click or key press on this one (xdg-activation).
     *
     * For what the user opens from here in another app, which may be already running: launch()
     * does it all. Ask right when handling the event, before closing what got it (a menu…): the
     * compositor checks that it went to this app.
     *
     * @param done Called with it, or with an empty string if there's none: usually one roundtrip
     *             later, but right away if it can't be asked for.
     * @param appId The app it's for, if known.
     */
    void requestActivationToken(std::function<void(const std::string &token)> done, const std::string &appId = {}) noexcept;

    /**
     * @brief Starts a program because of the user's latest click or key press, letting its window
     *        (a new one, or one of the instance already running) take the focus.
     *
     * It's CZProcess::SpawnDetached() with a requestActivationToken() in its environment
     * (`XDG_ACTIVATION_TOKEN`), e.g. `launch({ "cz-settings", "accounts" })`.
     */
    void launch(std::vector<std::string> argv, std::vector<std::string> env = {}) noexcept;

    /**
     * @brief Plays one of Cuarzo's interface sounds, e.g. "mail-sent" (a sound theme name).
     *
     * Asks Crystals (org.cuarzo.Crystals PlayInterfaceSound on the session bus), which plays it
     * through the alert output unless the user turned interface sounds off (Settings, Sound).
     * Does nothing elsewhere. Doesn't wait.
     */
    static void PlayInterfaceSound(const std::string &name) noexcept;

    /** @brief Shows the About window (see setAbout()), activated with @p activationToken. */
    void showAbout(const std::string &activationToken = {}) noexcept;
private:
    friend class MSurface;
    friend class MScreen;
    friend struct MWlRegistry;
    friend struct MWlPointer;
    friend class MCursor;
    friend struct MWlOutput;
    friend struct MLvrBackgroundBlurManager;
    friend struct MLvrPrivateHandleManager;

    MApp(const MOptions &options) noexcept : m_options(options) {}
public:
    ~MApp() noexcept;
private:
    void initColorScheme() noexcept;
    CZColorScheme m_colorScheme { CZColorScheme::Light };
    std::shared_ptr<CZColorSchemeMonitor> m_colorSchemeMonitor;

    bool init() noexcept;
    void updateSurfaces();
    void updateSurface(MSurface *surface);
    std::shared_ptr<CZCore> m_core;
    std::shared_ptr<RCore> m_ream;
    std::shared_ptr<AKApp> m_kay;
    std::shared_ptr<CZEventSource> m_source;

    bool m_running { false };
    int m_exitCode { 0 };
    std::string m_appId, m_privateHandle;
    std::vector<MSurface*> m_surfaces;
    std::vector<MScreen*> m_screens, m_pendingScreens;
    CZBitset<MaskingCapabilities> m_maskingcaps;

    std::optional<CZPointerScrollEvent> m_pendingScrollEvent;
    MOptions m_options;

    // ext_session_lock_manager_v1: the global (bound only when used, see sessionLockManager())
    UInt32 m_sessionLockGlobalName { 0 };
    UInt32 m_sessionLockGlobalVersion { 0 };
    std::unique_ptr<MSessionLockManager> m_sessionLockManager;

    // setCursorImage(): its buffer. m_cursorImage is 0 without one, and another number for each
    // image set (so MCursor knows when to send it)
    wl_buffer *m_cursorBuffer { nullptr };
    SkIPoint m_cursorHotspot { 0, 0 };
    Int32 m_cursorScale { 1 };
    UInt32 m_cursorImage { 0 }, m_cursorImageCount { 0 };

    // Animations are stepped when a frame is due (a frame callback came), not on CZCore's fixed
    // timer: the values drawn are then the ones for that moment. See syncAnimations()
    void syncAnimations() noexcept;
    std::unique_ptr<CZTimer> m_animationsFallback;
    UInt32 m_animationsMs { 0 };
    bool m_frameDone { false };
};

#endif // MAPPLICATION_H
