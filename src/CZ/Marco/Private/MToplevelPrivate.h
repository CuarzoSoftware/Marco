#ifndef MTOPLEVELPRIVATE_H
#define MTOPLEVELPRIVATE_H

#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/AK/Nodes/AKWindowButtonGroup.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Marco/Roles/MDialog.h>
#include <CZ/Marco/Roles/MMenu.h>
#include <functional>
#include <memory>
#include <vector>
#include <CZ/Marco/Protocols/XdgShell/xdg-shell-client.h>
#include <CZ/Marco/Protocols/XdgDecoration/xdg-decoration-unstable-v1-client.h>
#include <CZ/Marco/Protocols/XdgForeign/xdg-foreign-unstable-v2-client.h>

class CZ::MToplevel::Imp
{
public:
    Imp(MToplevel &obj) noexcept;
    MToplevel &obj;

    std::string title;

    // App helpers (see later(), showDialog() and showMenu())
    std::unique_ptr<MDialog> dialog;
    std::unique_ptr<MMenu> menu;
    CZTimer laterTimer;
    std::vector<std::function<void()>> later;
    bool keepsKeyboardFocus { false };
    bool mapMaximized { false }; // setMaximized(true) while unmapped: asked again when it's mapped
    std::string appId; // setAppId(): empty, the app's
    SkISize minSize { 0, 0 }, maxSize { 0, 0 }; // 0: no limit
    CZBitset<WMCapabilities> allowedCaps { WindowMenuCap | MaximizeCap | FullscreenCap | MinimizeCap };

    // From the last xdg_surface_configure
    CZBitset<CZWindowState> currentStates;
    CZBitset<WMCapabilities> currentWMCaps;
    DecorationMode currentDecorationMode { ClientSide };
    SkISize currentSuggestedSize { 0, 0 };
    SkISize currentSuggestedBounds { 0, 0 };
    UInt32 configureSerial { 0 };

    // From xdg_toplevel_configure but not yet xdg_surface_configure(d)
    CZBitset<CZWindowState> pendingStates;
    CZBitset<WMCapabilities> pendingWMCaps;
    SkISize pendingSuggestedSize { 0, 0 };
    SkISize pendingSuggestedBounds { 0, 0 };
    DecorationMode pendingDecorationMode { ClientSide };

    CZWeak<MToplevel> parentToplevel;

    // Another app's window as the parent (see setForeignParent())
    std::string foreignParentHandle;
    zxdg_imported_v2 *imported { nullptr };
    void destroyImported() noexcept;
    static inline zxdg_imported_v2_listener importedListener;
    static void zxdg_imported_destroyed(void *data, zxdg_imported_v2 *imported);
    // The default shadow decorations installed by MToplevel; nulls itself if the app replaces them.
    CZWeak<MShadowDecorations> shadow;
    std::unordered_set<MToplevel*> childToplevels;
    std::unordered_set<MPopup*> childPopups;

    // The AKWindowButtonGroup nodes of the window (their clicks handled, see syncWindowButtons())
    std::vector<CZWeak<AKWindowButtonGroup>> windowButtonGroups;

    /**
     * Finds the AKWindowButtonGroup nodes of the window: their buttons' clicks perform their actions
     * (close, minimize, maximize, fullscreen), and they're hidden while the window doesn't need them
     * (fullscreen, or decorated by the compositor, which draws its own).
     */
    void syncWindowButtons() noexcept;
    void windowButtonClicked(AKWindowButton::Type type) noexcept;

    void applyPendingParent() noexcept;
    void applyPendingChildren() noexcept;

    // Wayland
    xdg_surface *xdgSurface { nullptr };
    xdg_toplevel *xdgToplevel { nullptr };
    zxdg_toplevel_decoration_v1 *xdgDecoration { nullptr };
    static inline xdg_surface_listener xdgSurfaceListener;
    static inline xdg_toplevel_listener xdgToplevelListener;
    static inline zxdg_toplevel_decoration_v1_listener xdgDecorationListener;
    static void xdg_surface_configure(void *data, xdg_surface *xdgSurface, UInt32 serial);
    static void xdg_toplevel_configure(void *data, xdg_toplevel *xdgToplevel, Int32 width, Int32 height, wl_array *states);
    static void xdg_toplevel_close(void *data, xdg_toplevel *xdgToplevel);
    static void xdg_toplevel_configure_bounds(void *data, xdg_toplevel *xdgToplevel,Int32 width, Int32 height);
    static void xdg_toplevel_wm_capabilities(void *data, xdg_toplevel *xdgToplevel, wl_array *capabilities);

    static void xdg_decoration_configure(void *data, zxdg_toplevel_decoration_v1 *decoration, UInt32 mode);

    // Root node event filter
    void handleRootPointerButtonEvent(const CZPointerButtonEvent &event) noexcept;

    // The last press that started a window move (a second one soon after, at the same place, is a
    // double click: see handleRootPointerButtonEvent())
    UInt64 moveClickMs { 0 };
    SkPoint moveClickPos {};
    void handleRootPointerMoveEvent(const CZPointerMoveEvent &event) noexcept;
    void unmap() noexcept;
};

#endif // MTOPLEVELPRIVATE_H
