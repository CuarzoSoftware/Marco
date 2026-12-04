#ifndef MSUBSURFACEPRIVATE_H
#define MSUBSURFACEPRIVATE_H

#include <CZ/Marco/Roles/MSubsurface.h>

class CZ::MSubsurface::Imp
{
public:
    Imp(MSubsurface &obj) noexcept;
    MSubsurface &obj;
    SkIPoint pos { 0, 0 };       // Given to setPos() (relative to origin)
    SkIPoint sentPos { 0, 0 };   // Sent to the compositor (relative to the parent surface)
    MSubsurface::CoordinatesOrigin origin { MSubsurface::CoordinatesOrigin::ParentSurface };
    CZWeak<MSurface> parent;
    wl_subsurface *wlSubSurface { nullptr };
    std::list<MSubsurface*>::iterator parentLink;
    bool posChanged { false };

    /// pos relative to the parent surface (adding its decoration margins for ParentContent).
    SkIPoint surfacePos() const noexcept;

    /// Sends surfacePos() if it changed (applied when the parent commits, which is requested).
    void syncPos() noexcept;
};

#endif // MSUBSURFACEPRIVATE_H
