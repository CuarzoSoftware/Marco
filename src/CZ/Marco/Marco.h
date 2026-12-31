#ifndef MARCO_H
#define MARCO_H

#include <CZ/AK/AK.h>

namespace CZ
{
    class MApp;
    struct MAppRequest;
    class MScreen;

    class MSurface;
    class MToplevel;
    class MPopup;
    class MLayerSurface;
    class MSessionLockSurface;
    class MSubsurface;
    class MFlyingSurface;

    class MMenu;
    class MPopover;
    class MEmojiPopover;
    class MInputMethod;
    class MInputPopup;
    class MTooltip;
    class MHelpTag;
    class MDND;
    class MDNDOffer;
    class MFileChooser;
    struct MWlDataDevice;

    class MTheme;
    class MDecorations;
    class MShadowDecorations;
    class MRootSurfaceNode;
    class MVibrancyView;
    class MSidebar;
    class MDialog;
    class MAboutWindow;
    class MCommands;
    class MDragBadge;
    class MPanelWindow;
    class MColorPanel;
    class MColorWell;
    namespace HNClientAPI { class HNClient; }
    class MMenuView;
    class MMenuItem;
    class MMenuAction;
    class MMenuDivider;
    class MMenuShortcut;
    struct MMenuStyle;
    class MPopUpButton;

    /* Input */
    class MPointer;
    class MKeyboard;

    /* Extensions */
    class MForeignToplevelManager;
    class MForeignToplevel;
    class MSessionLockManager;
    class MOutputManager;
    class MOutputHead;
    class MOutputMode;

    template <class T> class MProxy;

    /// @cond INTERNAL
    MPointer &pointer() noexcept;
    MKeyboard &keyboard() noexcept;
    /// @endcond
};

struct wl_display;
struct wl_registry;
struct wl_shm;
struct wl_compositor;
struct wl_subcompositor;
struct xdg_wm_base;
struct zxdg_decoration_manager_v1;
struct wl_seat;
struct wl_pointer;
struct wl_keyboard;
struct wp_viewporter;
struct zwlr_layer_shell_v1;
struct zwlr_foreign_toplevel_manager_v1;
struct zwlr_output_manager_v1;
struct zxdg_output_manager_v1;
struct zxdg_output_v1;
struct lvr_background_blur_manager;
struct lvr_svg_path_manager;
struct lvr_invisible_region_manager;
struct lvr_private_handle_manager;
struct ext_image_copy_capture_manager_v1;
struct ext_foreign_toplevel_list_v1;
struct ext_foreign_toplevel_image_capture_source_manager_v1;
struct wp_cursor_shape_manager_v1;
struct xdg_activation_v1;
struct zxdg_importer_v2;
struct wp_cursor_shape_device_v1;
/** @brief %Wayland tablet-v2 manager. */
struct zwp_tablet_manager_v2;
/** @brief %Wayland tablet-v2 seat. */
struct zwp_tablet_seat_v2;
struct ext_session_lock_manager_v1;

#endif // MARCO_H
