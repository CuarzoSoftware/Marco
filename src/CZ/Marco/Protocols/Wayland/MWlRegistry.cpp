#include <CZ/Marco/Protocols/Wayland/MWlRegistry.h>
#include <CZ/Marco/Protocols/Wayland/MWlOutput.h>
#include <CZ/Marco/Protocols/Wayland/MWlSeat.h>
#include <CZ/Marco/Protocols/Viewporter/viewporter-client.h>
#include <CZ/Marco/Protocols/XdgShell/MXdgWmBase.h>
#include <CZ/Marco/Protocols/LvrPrivateHandle/lvr-private-handle-client.h>
#include <CZ/Marco/Protocols/LvrPrivateHandle/MLvrPrivateHandleManager.h>
#include <CZ/Marco/Protocols/XdgDecoration/xdg-decoration-unstable-v1-client.h>
#include <CZ/Marco/Protocols/LvrBackgroundBlur/MLvrBackgroundManager.h>
#include <CZ/Marco/Protocols/LvrInvisibleRegion/lvr-invisible-region-client.h>
#include <CZ/Marco/Protocols/LvrSvgPath/lvr-svg-path-client.h>
#include <CZ/Marco/Protocols/WlrLayerShell/wlr-layer-shell-unstable-v1-client.h>
#include <CZ/Marco/Protocols/CursorShape/cursor-shape-v1-client.h>
#include <CZ/Marco/Protocols/PointerGestures/MPointerGestures.h>
#include <CZ/Marco/Protocols/Tablet/MTablet.h>
#include <CZ/Marco/Protocols/TextInput/MTextInput.h>
#include <CZ/Marco/Protocols/InputMethod/MInputMethodPrivate.h>
#include <CZ/Marco/Protocols/Tablet/tablet-v2-client.h>
#include <CZ/Marco/Protocols/XdgActivation/xdg-activation-v1-client.h>
#include <CZ/Marco/Protocols/XdgForeign/xdg-foreign-unstable-v2-client.h>
#include <CZ/Marco/Protocols/ImageCapture/ext-image-capture-source-v1-client.h>
#include <CZ/Marco/Protocols/ImageCapture/ext-foreign-toplevel-list-v1-client.h>
#include <CZ/Marco/Extensions/MForeignToplevel.h>
#include <algorithm>
#include <CZ/Marco/Protocols/ImageCapture/ext-image-copy-capture-v1-client.h>
#include <CZ/Marco/Protocols/WlrForeignToplevel/MWlrForeignToplevelManager.h>
#include <CZ/Marco/Protocols/WlrOutputManagement/MWlrOutputManager.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/Protocols/XdgOutput/MXdgOutput.h>
#include <CZ/Marco/Protocols/SessionLock/ext-session-lock-v1-client.h>

using namespace CZ;

void MWlRegistry::global(void *data, wl_registry *registry, UInt32 name, const char *interface, UInt32 version)
{
    auto app { MApp::Get() };
    auto &wl { *static_cast<MApp::Wayland*>(data) };

    if (!wl.shm && strcmp(interface, wl_shm_interface.name) == 0)
    {
        wl.shm.set(wl_registry_bind(registry, name, &wl_shm_interface, version), name);
    }
    else if (!wl.privateHandleManager && strcmp(interface, lvr_private_handle_manager_interface.name) == 0)
    {
        wl.privateHandleManager.set(wl_registry_bind(registry, name, &lvr_private_handle_manager_interface, version));
        lvr_private_handle_manager_add_listener(wl.privateHandleManager, &MLvrPrivateHandleManager::Listener, NULL);
    }
    else if (!wl.compositor && strcmp(interface, wl_compositor_interface.name) == 0)
    {
        wl.compositor.set(wl_registry_bind(registry, name, &wl_compositor_interface, version), name);
    }
    else if (!wl.subCompositor && strcmp(interface, wl_subcompositor_interface.name) == 0)
    {
        wl.subCompositor.set(wl_registry_bind(registry, name, &wl_subcompositor_interface, version), name);
    }
    else if (!wl.xdgWmBase && strcmp(interface, xdg_wm_base_interface.name) == 0)
    {
        wl.xdgWmBase.set(wl_registry_bind(registry, name, &xdg_wm_base_interface, version), name);
        xdg_wm_base_add_listener(wl.xdgWmBase, &MXdgWmBase::Listener, NULL);
    }
    else if (strcmp(interface, wl_output_interface.name) == 0)
    {
        wl_output *output = (wl_output*)wl_registry_bind(registry, name, &wl_output_interface, version);
        MScreen *screen { new MScreen(output, name) };
        wl_output_set_user_data(output, screen);
        wl_output_add_listener(output, &MWlOutput::Listener, screen);
        MApp::Get()->m_pendingScreens.push_back(screen);
        MXdgOutput::Create(*screen);
    }
    else if (!wl.xdgOutputManager && strcmp(interface, zxdg_output_manager_v1_interface.name) == 0)
    {
        wl.xdgOutputManager.set(wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface, std::min<UInt32>(version, 3)), name);

        // The screens bound before it
        for (MScreen *screen : app->m_pendingScreens)
            MXdgOutput::Create(*screen);

        for (MScreen *screen : app->m_screens)
            MXdgOutput::Create(*screen);
    }
    else if (!wl.dataDeviceManager && strcmp(interface, wl_data_device_manager_interface.name) == 0)
    {
        wl.dataDeviceManager.set(wl_registry_bind(registry, name, &wl_data_device_manager_interface, std::min(version, 3u)), name);
    }
    else if (!wl.seat && strcmp(interface, wl_seat_interface.name) == 0)
    {
        wl.seat.set(wl_registry_bind(registry, name, &wl_seat_interface, std::min(version, 9u)), name);
        wl_seat_add_listener(wl.seat, &MWlSeat::Listener, NULL);
        MTablet::MakeSeat();
        MTextInput::SeatBound();
    }
    else if (!wl.xdgDecorationManager && strcmp(interface, zxdg_decoration_manager_v1_interface.name) == 0)
    {
        wl.xdgDecorationManager.set(wl_registry_bind(registry, name, &zxdg_decoration_manager_v1_interface, version), name);
    }
    else if (!wl.viewporter && strcmp(interface, wp_viewporter_interface.name) == 0)
    {
        wl.viewporter.set(wl_registry_bind(registry, name, &wp_viewporter_interface, version), name);
    }
    else if (!wl.layerShell && strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0)
    {
        wl.layerShell.set(wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, version), name);
    }
    else if (!wl.backgroundBlurManager && strcmp(interface, lvr_background_blur_manager_interface.name) == 0)
    {
        wl.backgroundBlurManager.set(wl_registry_bind(registry, name, &lvr_background_blur_manager_interface,
            std::min(version, UInt32(lvr_background_blur_manager_interface.version))), name);
        lvr_background_blur_manager_add_listener(wl.backgroundBlurManager, &MLvrBackgroundBlurManager::Listener, NULL);
    }
    else if (!wl.svgPathManager && strcmp(interface, lvr_svg_path_manager_interface.name) == 0)
    {
        wl.svgPathManager.set(wl_registry_bind(registry, name, &lvr_svg_path_manager_interface, version), name);
    }
    else if (!wl.invisibleRegionManager && strcmp(interface, lvr_invisible_region_manager_interface.name) == 0)
    {
        wl.invisibleRegionManager.set(wl_registry_bind(registry, name, &lvr_invisible_region_manager_interface, version), name);
    }
    else if (app->m_options.extensions.has(MForeignToplevelManagerExt) && !wl.toplevelCaptureSourceManager &&
             strcmp(interface, ext_foreign_toplevel_image_capture_source_manager_v1_interface.name) == 0)
    {
        wl.toplevelCaptureSourceManager.set(wl_registry_bind(registry, name, &ext_foreign_toplevel_image_capture_source_manager_v1_interface, 1), name);
    }
    else if (app->m_options.extensions.has(MForeignToplevelManagerExt) && !wl.foreignToplevelList &&
             strcmp(interface, ext_foreign_toplevel_list_v1_interface.name) == 0)
    {
        // Their identifiers match the wlr handles' (v4 identifier event): used to capture them
        wl.foreignToplevelList.set(wl_registry_bind(registry, name, &ext_foreign_toplevel_list_v1_interface, 1), name);
        MForeignToplevel::ToplevelListBound(wl.foreignToplevelList);
    }
    else if (!wl.imageCopyCaptureManager && strcmp(interface, ext_image_copy_capture_manager_v1_interface.name) == 0)
    {
        wl.imageCopyCaptureManager.set(wl_registry_bind(registry, name, &ext_image_copy_capture_manager_v1_interface, 1), name);
    }
    else if (!app->m_sessionLockGlobalName && strcmp(interface, ext_session_lock_manager_v1_interface.name) == 0)
    {
        // Bound only if used (see MApp::sessionLockManager())
        app->m_sessionLockGlobalName = name;
        app->m_sessionLockGlobalVersion = version;
    }
    else if (!wl.cursorShapeManager && strcmp(interface, wp_cursor_shape_manager_v1_interface.name) == 0)
    {
        wl.cursorShapeManager.set(wl_registry_bind(registry, name, &wp_cursor_shape_manager_v1_interface, version), name);
    }
    else if (!wl.tabletManager && strcmp(interface, zwp_tablet_manager_v2_interface.name) == 0)
    {
        wl.tabletManager.set(wl_registry_bind(registry, name, &zwp_tablet_manager_v2_interface, std::min<UInt32>(version, 2)), name);
        MTablet::MakeSeat();
    }
    else if (MPointerGestures::Bind(registry, name, interface, version))
    {
        // Touchpad pinches and swipes
    }
    else if (MTextInput::Bind(registry, name, interface, version))
    {
        // Input methods
    }
    else if (MInputMethod::Imp::Bind(registry, name, interface))
    {
        // This app as an input method, see MInputMethod
    }
    else if (!wl.activation && strcmp(interface, xdg_activation_v1_interface.name) == 0)
    {
        wl.activation.set(wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1), name);
    }
    else if (!wl.importer && strcmp(interface, zxdg_importer_v2_interface.name) == 0)
    {
        wl.importer.set(wl_registry_bind(registry, name, &zxdg_importer_v2_interface, 1), name);
    }
    else if (app->m_options.extensions.has(MForeignToplevelManagerExt) && !wl.foreignToplevelManager && strcmp(interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0)
    {
        wl.foreignToplevelManager.set(wl_registry_bind(registry, name, &zwlr_foreign_toplevel_manager_v1_interface, std::min<UInt32>(version, 4)), name);
        zwlr_foreign_toplevel_manager_v1_add_listener(wl.foreignToplevelManager, &MWlrForeignToplevelManager::Listener, nullptr);
        MWlrForeignToplevelManager::bound();
    }
    else if (app->m_options.extensions.has(MOutputManagerExt) && !wl.outputManager && strcmp(interface, zwlr_output_manager_v1_interface.name) == 0)
    {
        wl.outputManager.set(wl_registry_bind(registry, name, &zwlr_output_manager_v1_interface, std::min<UInt32>(version, 4)), name);
        zwlr_output_manager_v1_add_listener(wl.outputManager, &MWlrOutputManager::Listener, nullptr);
    }
}

void MWlRegistry::global_remove(void *data, wl_registry *registry, UInt32 name)
{
    CZ_UNUSED(data)
    CZ_UNUSED(registry)

    auto app { MApp::Get() };

    // Not available anymore (a manager already bound stays valid)
    if (name == app->m_sessionLockGlobalName)
    {
        app->m_sessionLockGlobalName = 0;
        app->m_sessionLockGlobalVersion = 0;
    }

    for (size_t i = 0; i < app->m_screens.size(); i++)
    {
        if (app->m_screens[i]->m_proxy.name() == name)
        {
            if (app->m_running)
                app->onScreenUnplugged.notify(*app->m_screens[i]);

            delete app->m_screens[i];
            app->m_screens[i] = app->m_screens.back();
            app->m_screens.pop_back();
            break;
        }
    }

    for (size_t i = 0; i < app->m_pendingScreens.size(); i++)
    {
        if (app->m_pendingScreens[i]->m_proxy.name() == name)
        {
            delete app->m_pendingScreens[i];
            app->m_pendingScreens[i] = app->m_pendingScreens.back();
            app->m_pendingScreens.pop_back();
            break;
        }
    }
}
