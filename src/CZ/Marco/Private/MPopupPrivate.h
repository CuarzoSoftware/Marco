#ifndef MPOPUPPRIVATE_H
#define MPOPUPPRIVATE_H

#include <CZ/Marco/Protocols/XdgShell/xdg-shell-client.h>
#include <CZ/Marco/Roles/MPopup.h>
#include <CZ/AK/Nodes/AKNode.h>
#include <CZ/Core/CZWeak.h>

class CZ::MPopup::Imp
{
public:
    Imp(MPopup &obj) noexcept;
    MPopup &obj;
    SkIRect anchorRect { -1, -1, -1, -1 };
    SkIPoint offset { 0, 0 };
    Anchor anchor { Anchor::TopLeft };
    Gravity gravity { Gravity::BottomRight };
    CZBitset<ConstraintAdjustment> constraintAdjustment { ConstraintAdjustment::All };
    std::shared_ptr<CZInputEvent> grab;
    UInt32 configureSerial { 0 };

    SkIRect currentAssignedRect { 0, 0, 0, 0 };
    SkIRect pendingAssignedRect { 0, 0, 0, 0 };

    // Set by the user
    CZWeak<MSurface> parent;

    // When actually applied
    bool paramsChanged { true };
    std::unordered_set<MPopup*> childPopups;
    xdg_surface *xdgSurface { nullptr };
    xdg_popup *xdgPopup { nullptr };
    static inline xdg_surface_listener xdgSurfaceListener;
    static inline xdg_popup_listener xdgPopupListener;
    static void xdg_surface_configure(void *data, xdg_surface *xdgSurface, UInt32 serial);
    static void xdg_popup_configure(void *data, xdg_popup *xdgPopup, Int32 x, Int32 y, Int32 width, Int32 height);
    static void xdg_popup_done(void *data, xdg_popup *xdgPopup);
    static void xdg_popup_repositioned(void *data, xdg_popup *xdgPopup, UInt32 token);

    // Size sent in the last positioner. When the popup's size changes while mapped it must be
    // repositioned (xdg_popup.reposition), otherwise the compositor keeps its old top-left corner
    // and e.g. a popup above its anchor grows downwards over it.
    SkISize positionerSize { 0, 0 };
    UInt32 repositionToken { 0 };
    bool pendingReposition { false };

    SkISize calculatePositionerSize() noexcept;
    xdg_positioner *createPositioner() noexcept;
    void create() noexcept;
    void destroy() noexcept;
    void unsetParent() noexcept;
    void setParent(MSurface *surface) noexcept;

    /* Clicking a button again closes the menu or popover it opened, instead of opening it again:
     * the press closes it (MToplevel unmaps child popups on press, or the compositor dismisses it,
     * often just before the press reaches the app), then the click that follows opens it from the
     * same node. MMenu::popup() and MPopover::popup() skip that open (see ClickClosed()). */
    CZWeak<AKNode> anchorNode;   // What MMenu::popup() / MPopover::popup() opened it from
    void closedByPress() noexcept; // Unmapped by a press (or dismissed by the compositor)
    static void Pressed() noexcept; // Each pointer press the app gets (MWlPointer)
    static bool ClickClosed(const AKNode &anchor, const CZInputEvent *grab) noexcept;
    static inline UInt64 Presses { 0 };
    static inline UInt32 LastPressMs { 0 };
    static inline CZWeak<AKNode> ClosedAnchor;
    static inline UInt64 ClosedPresses { 0 };
    static inline UInt32 ClosedMs { 0 };
};

#endif // MPOPUPPRIVATE_H
