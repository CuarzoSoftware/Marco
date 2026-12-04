#ifndef MSURFACEPRIVATE_H
#define MSURFACEPRIVATE_H

#include <CZ/Marco/Protocols/LvrBackgroundBlur/lvr-background-blur-client.h>
#include <CZ/Marco/Protocols/LvrInvisibleRegion/lvr-invisible-region-client.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/Nodes/MRootSurfaceNode.h>
#include <CZ/Marco/Nodes/MDecorations.h>
#include <CZ/AK/Nodes/AKImage.h>
#include <CZ/Core/CZBorderRadius.h>
#include <memory>
#include <optional>
#include <string>
#include <CZ/skia/core/SkPath.h>

class CZ::MSurface::Imp
{
public:

    enum Flags
    {
        PendingUpdate             = 1 << 0,

        // Commit even if pending callback
        ForceUpdate               = 1 << 1,

        // The surface is actually mapped
        Mapped                    = 1 << 2,

        // The user wants to map the surface
        UserMapped                = 1 << 3,

        // Shared between some roles
        PendingNullCommit         = 1 << 4,
        PendingFirstConfigure     = 1 << 5,
        PendingConfigureAck       = 1 << 6,
        PendingChildren           = 1 << 7,
        PendingParent             = 1 << 8,
        DecorationsEnabled        = 1 << 9,
        HasBufferAttached         = 1 << 10,
        Last                      = 1 << 11,
    };

    enum TmpFlags
    {
        ScaleChanged              = 1 << 0,
        ScreensChanged            = 1 << 1,
        PreferredScaleChanged     = 1 << 2,
    };

    Imp(MSurface &obj) noexcept;
    MSurface &obj;

    // Cleared after onUpdate
    CZBitset<TmpFlags> tmpFlags;

    // Persistent
    CZBitset<Flags> flags { DecorationsEnabled };

    // Kay
    std::shared_ptr<AKScene> scene;
    std::shared_ptr<AKTarget> target;
    MRootSurfaceNode root;

    // Decorations (shadow, ...). nullptr = none.
    std::unique_ptr<MDecorations> decorations;

    // Rounded content corners. The rect tracks the content area; radii are user-set. The 4 masks
    // (DstIn) live under root, rendered after the central node and before the decorations, so they
    // round the content without carving the shadow. Order in root: [central node][masks][decorations].
    CZBorderRadius borderRadius {};
    AKImage cornerRadius[4]; // TL, TR, BR, BL

    // Custom Wayland input region (surface-local), see MSurface::setCustomInputRegion().
    std::optional<SkRegion> customInputRegion;

    // Blur mask path (central-node-local), see MSurface::setBlurMaskPath(), and the SVG commands
    // last sent for it (surface-local), to only resend it when it changes.
    std::optional<SkPath> blurMaskPath;
    std::string sentBlurMaskSVG;

    // Current wl_surface scale factor
    Int32 scale { 1 };

    // If not set by the compositor the max wl_output scale is used
    Int32 preferredBufferScale { -1 };

    // Intersected screens
    std::set<MScreen*> screens;

    // Surface size
    SkISize size { 0, 0 };

    // Vibrancy: the compositor's (current: acknowledged) and the one the nodes were told (see
    // updateVibrancyState())
    AKVibrancyState currentVibrancyState { AKVibrancyState::Disabled };
    AKVibrancyState pendingVibrancyState { AKVibrancyState::Disabled };
    AKVibrancyState vibrancyState { AKVibrancyState::Disabled };

    /**
     * The compositor's vibrancy state, but disabled while the surface is a fullscreen toplevel (its
     * background is opaque: nothing behind it to blur). Tells the nodes (AKVibrancyEvent) if it
     * changed.
     */
    void updateVibrancyState() noexcept;

    UInt32 callbackSendMs { 0 };
    wl_callback *wlCallback { nullptr };
    wl_surface *wlSurface { nullptr };
    wp_viewport *wlViewport { nullptr };
    lvr_background_blur *backgroundBlur { nullptr };
    lvr_invisible_region *invisibleRegion { nullptr };

    // Last color scheme sent to the compositor for the blur (protocol initial value is unknown).
    CZColorScheme sentBlurScheme { CZColorScheme::Unknown };
    // Informs the compositor of the surface's color scheme via the background-blur protocol.
    void updateBlurColorScheme() noexcept;

    // See MSurface::setBlurMaterial(). The last one sent: radius, saturation and tint (nullopt:
    // unset, the protocol's initial value).
    std::optional<MBlurMaterial> blurMaterial;
    std::optional<std::tuple<wl_fixed_t, wl_fixed_t, UInt32>> sentBlurMaterial;
    // Sends the material (resolved for the current color scheme) if it changed. Returns true if sent.
    bool updateBlurMaterial(bool scheduleCommit) noexcept;

    // See MSurface::setBlurOpacity(). The last one sent (the protocol's initial value is 1).
    SkScalar blurOpacity { 1.f };
    wl_fixed_t sentBlurOpacity { wl_fixed_from_int(1) };
    // Sends blurOpacity * the surface opacity if it changed. Returns true if sent.
    bool updateBlurOpacity(bool scheduleCommit) noexcept;

    std::shared_ptr<RWLSwapchain> swapchain;

    std::list<MSubsurface*> subSurfaces;
    SkIRect decorationMargins { 0, 0, 0, 0 }; // Applied to the layout (see syncDecorationsMargins())

    Role role;
    size_t appLink;

    // Creates a wl_surface and wp_viewporter
    // Prev surface and viewporter are destroyed
    void createSurface() noexcept;
    bool createCallback() noexcept;
    void setMapped(bool mapped) noexcept;

    /**
     * @brief Sets the surface size and resizes the swapchain if needed.
     *
     * @param size The logical surface size in points.
     * @param step Buffer allocation granularity in pixels.
     *
     * @return true if the surface size or swapchain size changed.
     */
    bool resizeBuffer(SkISize size, Int32 step = 1) noexcept;

    static void wl_surface_enter(void *data, wl_surface *surface, wl_output *output);
    static void wl_surface_leave(void *data,wl_surface *surface, wl_output *output);
    static void wl_surface_preferred_buffer_scale(void *data, wl_surface *surface, Int32 factor);
    static void wl_surface_preferred_buffer_transform(void *data, wl_surface *surface, UInt32 transform);
    static void wl_callback_done(void *data, wl_callback *callback, UInt32 ms);

    static void background_blur_state(void *data, lvr_background_blur *backgroundBlur, UInt32 state);
    static void background_blur_configure(void *data, lvr_background_blur *backgroundBlur, UInt32 serial);
};

#endif // MSURFACEPRIVATE_H
