#include <CZ/Core/CZMouseSettings.h>
#include <CZ/AK/AKLog.h>
#include <CZ/Marco/Protocols/Wayland/MWlTouch.h>
#include <CZ/Marco/Private/MToplevelPrivate.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/MTheme.h>

#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZTime.h>
#include <cmath>
#include <CZ/Core/Events/CZWindowStateEvent.h>
#include <CZ/Core/Events/CZCloseEvent.h>

using namespace CZ;

MToplevel::Imp::Imp(MToplevel &obj) noexcept : obj(obj)
{
    obj.MSurface::imp()->flags.add(MSurface::Imp::PendingNullCommit);
    xdgSurfaceListener.configure = xdg_surface_configure;
    xdgToplevelListener.configure = xdg_toplevel_configure;
    xdgToplevelListener.configure_bounds = xdg_toplevel_configure_bounds;
    xdgToplevelListener.close = xdg_toplevel_close;
    xdgToplevelListener.wm_capabilities = xdg_toplevel_wm_capabilities;
    xdgDecorationListener.configure = xdg_decoration_configure;
    importedListener.destroyed = zxdg_imported_destroyed;
}

void MToplevel::Imp::destroyImported() noexcept
{
    foreignParentHandle.clear();

    if (imported)
    {
        zxdg_imported_v2_destroy(imported);
        imported = nullptr;
    }
}

void MToplevel::Imp::zxdg_imported_destroyed(void *data, zxdg_imported_v2 */*imported*/)
{
    // The handle is invalid or the other app's window is gone
    auto &role { *static_cast<MToplevel*>(data) };
    role.imp()->destroyImported();
}

void MToplevel::Imp::applyPendingParent() noexcept
{
    if (!obj.MSurface::imp()->flags.has(MSurface::Imp::PendingParent))
        return;

    obj.MSurface::imp()->flags.remove(MSurface::Imp::PendingParent);

    // Another app's window (see setForeignParent()), unless there's a parent of this app
    if (!parentToplevel && imported && obj.wlSurface())
    {
        zxdg_imported_v2_set_parent_of(imported, obj.wlSurface());
        return;
    }

    xdg_toplevel_set_parent(xdgToplevel, parentToplevel ? parentToplevel->imp()->xdgToplevel : nullptr);
}

void MToplevel::Imp::applyPendingChildren() noexcept
{
    if (!obj.MSurface::imp()->flags.has(MSurface::Imp::PendingChildren))
        return;

    obj.MSurface::imp()->flags.remove(MSurface::Imp::PendingChildren);

    for (const auto &child : childToplevels)
        xdg_toplevel_set_parent(child->imp()->xdgToplevel, xdgToplevel);
}

void MToplevel::Imp::xdg_surface_configure(void *data, xdg_surface */*xdgSurface*/, UInt32 serial)
{
    auto &role { *static_cast<MToplevel*>(data) };

    /* Sent before the compositor got the null commit that unmapped it (e.g. it was activated as it
     * closed): unmapping reset the toplevel, so this serial isn't valid anymore and acking it is a
     * protocol error ("wrong configure serial"). The next map gets a configure of its own. */
    if (role.MSurface::imp()->flags.has(MSurface::Imp::PendingNullCommit))
        return;

    if (!role.MSurface::imp()->flags.has(MSurface::Imp::UserMapped))
    {
        xdg_surface_ack_configure(role.imp()->xdgSurface, serial);
        return;
    }

    role.MSurface::imp()->flags.add(MSurface::Imp::PendingConfigureAck);
    role.imp()->configureSerial = serial;

    bool notifyStates { role.MSurface::imp()->flags.has(MSurface::Imp::PendingFirstConfigure) };
    bool notifySuggestedSize { notifyStates };
    bool notifyBounds { false };
    bool notifyWMCaps { false };
    bool notifyDecoration { false };

    role.MSurface::imp()->flags.remove(MSurface::Imp::PendingFirstConfigure);

    const CZBitset<CZWindowState> stateChanges {
        (role.imp()->currentStates.get() ^ role.imp()->pendingStates.get()) & CZWinAllWindowStates };

    if (stateChanges.get() != 0)
    {
        role.imp()->currentStates = role.imp()->pendingStates;
        notifyStates = true;
    }

    if (role.imp()->pendingSuggestedSize != role.imp()->currentSuggestedSize)
    {
        role.imp()->currentSuggestedSize = role.imp()->pendingSuggestedSize;
        notifySuggestedSize = true;
    }

    if (role.imp()->pendingSuggestedBounds != role.imp()->currentSuggestedBounds)
    {
        notifyBounds = true;
        role.imp()->currentSuggestedBounds = role.imp()->pendingSuggestedBounds;
    }

    if (role.imp()->pendingWMCaps.get() != role.imp()->currentWMCaps.get())
    {
        role.imp()->currentWMCaps = role.imp()->pendingWMCaps;
        notifyWMCaps = true;
    }

    if (role.imp()->pendingDecorationMode != role.imp()->currentDecorationMode)
    {
        role.imp()->currentDecorationMode = role.imp()->pendingDecorationMode;
        notifyDecoration = true;
    }

    CZWeak<MToplevel> ref { &role };

    if (ref && notifyDecoration)
        role.decorationModeChanged();

    if (ref && notifyWMCaps)
        role.wmCapabilitiesChanged();

    if (notifySuggestedSize)
        role.suggestedSizeChanged();

    if (ref && notifyBounds)
        role.suggestedBoundsChanged();

    if (ref && notifyStates)
    {
        CZWindowStateEvent e {};
        e.newState = role.states();
        e.changes = stateChanges;
        CZCore::Get()->sendEvent(e, role.scene());
        role.update(true);
    }

    if (ref && !role.MSurface::imp()->flags.has(MSurface::Imp::Mapped))
    {
        xdg_toplevel_set_title(role.imp()->xdgToplevel, role.title().c_str());
        xdg_toplevel_set_app_id(role.imp()->xdgToplevel, role.appId().c_str());
        role.MSurface::imp()->setMapped(true);
        role.imp()->applyPendingParent();
        role.update(true);
    }
}

void MToplevel::Imp::xdg_toplevel_configure(void *data, xdg_toplevel *, Int32 width, Int32 height, wl_array *states)
{
    auto &role { *static_cast<MToplevel*>(data) };

    if (!role.MSurface::imp()->flags.has(MSurface::Imp::UserMapped))
        return;

    role.imp()->pendingStates.set(0);
    const UInt32 *stateVals = (UInt32*)states->data;
    for (UInt32 i = 0; i < states->size/sizeof(*stateVals); i++)
        role.imp()->pendingStates.add(1 << stateVals[i]);

    role.imp()->pendingStates.set(role.imp()->pendingStates.get() & CZWinAllWindowStates);

    // Just in case the compositor is insane
    role.imp()->pendingSuggestedSize.fWidth = width < 0 ? 0 : width;
    role.imp()->pendingSuggestedSize.fHeight = height < 0 ? 0 : height;
}

void MToplevel::Imp::xdg_toplevel_close(void *data, xdg_toplevel *)
{
    auto &role { *static_cast<MToplevel*>(data) };
    CZWeak<MToplevel> ref { &role };
    const bool accepted = CZCore::Get()->sendEvent(CZCloseEvent(), role);

    if (ref && accepted)
        role.setMapped(false);
}

void MToplevel::Imp::xdg_toplevel_configure_bounds(void *data, xdg_toplevel */*xdgToplevel*/, Int32 width, Int32 height)
{
    auto &role { *static_cast<MToplevel*>(data) };
    role.imp()->pendingSuggestedBounds = { width, height };
}

void MToplevel::Imp::xdg_toplevel_wm_capabilities(void *data, xdg_toplevel */*xdgToplevel*/, wl_array *capabilities)
{
    auto &role { *static_cast<MToplevel*>(data) };
    role.imp()->pendingWMCaps.set(0);

    const Int32 *caps { static_cast<const Int32*>(capabilities->data) };

    for (size_t i = 0; i < capabilities->size/sizeof(*caps); i++)
        role.imp()->pendingWMCaps.add(1 << caps[i]);
}

void MToplevel::Imp::xdg_decoration_configure(void *data, zxdg_toplevel_decoration_v1 *, UInt32 mode)
{
    auto &role { *static_cast<MToplevel*>(data) };
    role.imp()->pendingDecorationMode = (DecorationMode)mode;
}

void MToplevel::Imp::handleRootPointerButtonEvent(const CZPointerButtonEvent &event) noexcept
{
    // Once the views had it: a click out of a field leaves the keyboard to no one
    if (keepsKeyboardFocus && event.pressed)
        obj.later([this]{
            if (obj.mapped() && !obj.scene().keyboardFocus())
                obj.setKeyboardFocus(true);
        });

    if (!obj.visible() || event.button != BTN_LEFT || !event.pressed)
        return;

    const SkPoint &pointerPos { AKApp::Get()->pointer().pos() };
    const Int32 resizeMargins { MTheme::CSDResizeOutset };
    const Int32 moveTopMargin { MTheme::CSDMoveOutset };
    UInt32 resizeEdges { 0 };

    if (obj.worldRect().x() - resizeMargins <= pointerPos.x() && obj.worldRect().x() + 1 >= pointerPos.x())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_LEFT;
    else if (obj.worldRect().right() - 1 <= pointerPos.x() && obj.worldRect().right() + resizeMargins >= pointerPos.x())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_RIGHT;

    if (obj.worldRect().y() - resizeMargins <= pointerPos.y() && obj.worldRect().y() + 1 >= pointerPos.y())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_TOP;
    else if (obj.worldRect().bottom() - 1 <= pointerPos.y() && obj.worldRect().bottom() + resizeMargins >= pointerPos.y())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM;

    if (resizeEdges)
    {
        xdg_toplevel_resize(xdgToplevel, MApp::Get()->wl.seat, event.serial, resizeEdges);
        MWlTouch::Taken(event);
    }
    else if (
        obj.scene().pointerFocus() &&
        obj.scene().pointerFocus()->userCaps.has(UCWindowMove) &&
        obj.worldRect().x() <= pointerPos.x() &&
        obj.worldRect().right() >= pointerPos.x() &&
        obj.worldRect().y() <= pointerPos.y() &&
        obj.worldRect().y() + moveTopMargin >= pointerPos.y())
    {
        // Double clicked: maximized (or restored), like double clicking a title bar. Not moved
        const UInt64 now { CZTime::Ms() };
        const bool doubleClick { moveClickMs != 0 && now - moveClickMs <= CZMouseSettings::DoubleClickMs() &&
            std::abs(pointerPos.x() - moveClickPos.x()) <= MTheme::DoubleClickDistance &&
            std::abs(pointerPos.y() - moveClickPos.y()) <= MTheme::DoubleClickDistance };

        if (doubleClick)
        {
            moveClickMs = 0; // A third click starts over

            if (!obj.fullscreen())
                obj.setMaximized(!obj.maximized());

            return;
        }

        moveClickMs = now;
        moveClickPos = pointerPos;
        xdg_toplevel_move(xdgToplevel, MApp::Get()->wl.seat, event.serial);
        MWlTouch::Taken(event);
    }
}

void MToplevel::Imp::handleRootPointerMoveEvent(const CZPointerMoveEvent &event) noexcept
{
    if (!obj.visible() || obj.fullscreen())
    {
        obj.rootNode()->setCursor(CZCursorShape::Default);
        return;
    }

    const SkPoint &pointerPos { event.pos };
    const Int32 resizeMargins { MTheme::CSDResizeOutset };
    UInt32 resizeEdges { 0 };

    if (obj.worldRect().x() - resizeMargins <= pointerPos.x() && obj.worldRect().x() + 1 >= pointerPos.x())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_LEFT;
    else if (obj.worldRect().right() - 1 <= pointerPos.x() && obj.worldRect().right() + resizeMargins >= pointerPos.x())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_RIGHT;

    if (obj.worldRect().y() - resizeMargins <= pointerPos.y() && obj.worldRect().y() + 1 >= pointerPos.y())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_TOP;
    else if (obj.worldRect().bottom() - 1 <= pointerPos.y() && obj.worldRect().bottom() + resizeMargins >= pointerPos.y())
        resizeEdges |= XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM;

    if (resizeEdges == XDG_TOPLEVEL_RESIZE_EDGE_LEFT || resizeEdges == XDG_TOPLEVEL_RESIZE_EDGE_RIGHT)
        obj.rootNode()->setCursor(CZCursorShape::ResizeColumn);
    else if (resizeEdges == XDG_TOPLEVEL_RESIZE_EDGE_TOP || resizeEdges == XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM)
        obj.rootNode()->setCursor(CZCursorShape::ResizeRow);
    else if (resizeEdges == (XDG_TOPLEVEL_RESIZE_EDGE_TOP | XDG_TOPLEVEL_RESIZE_EDGE_LEFT))
        obj.rootNode()->setCursor(CZCursorShape::ResizeTL);
    else if (resizeEdges == (XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM | XDG_TOPLEVEL_RESIZE_EDGE_RIGHT))
        obj.rootNode()->setCursor(CZCursorShape::ResizeBR);
    else if (resizeEdges == (XDG_TOPLEVEL_RESIZE_EDGE_TOP | XDG_TOPLEVEL_RESIZE_EDGE_RIGHT))
        obj.rootNode()->setCursor(CZCursorShape::ResizeTR);
    else if (resizeEdges == (XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM | XDG_TOPLEVEL_RESIZE_EDGE_LEFT))
        obj.rootNode()->setCursor(CZCursorShape::ResizeBL);
    else
        obj.rootNode()->setCursor(CZCursorShape::Default);
}

void MToplevel::Imp::unmap() noexcept
{
    using SF = MSurface::Imp::Flags;
    obj.MSurface::imp()->flags.add(SF::PendingNullCommit);
    // The null attach below drops the content: the next map must render (and attach) again.
    obj.MSurface::imp()->flags.remove(SF::PendingConfigureAck | SF::PendingFirstConfigure | SF::HasBufferAttached);
    wl_surface_attach(obj.wlSurface(), nullptr, 0, 0);
    wl_surface_commit(obj.wlSurface());
    pendingStates.set(0);
    pendingSuggestedSize.setEmpty();
    configureSerial = 0;
    obj.MSurface::imp()->setMapped(false);
}
