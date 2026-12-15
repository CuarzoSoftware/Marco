#ifndef CZ_MPOINTERGESTURES_H
#define CZ_MPOINTERGESTURES_H

#include <CZ/Core/Cuarzo.h>
#include <cstring>

struct wl_registry;

namespace CZ
{
/**
 * @brief Touchpad gestures (pointer-gestures-unstable-v1): pinches and swipes, delivered as
 *        CZPointerPinch*Event and CZPointerSwipe*Event to the scene with the pointer focus.
 *
 * Kay hands them to the node under the pointer and its parents (see AKScene), which handle them
 * in their event() (e.g. a pinch zooming a picture).
 */
namespace MPointerGestures
{
    /// From the registry: binds the global if @p interface is it (returns true then).
    bool Bind(wl_registry *registry, UInt32 name, const char *interface, UInt32 version) noexcept;

    /// The seat's pointer was created.
    void PointerCreated() noexcept;
}
}

#endif // CZ_MPOINTERGESTURES_H
