#ifndef MWLTOUCH_H
#define MWLTOUCH_H

#include <wayland-client-protocol.h>
#include <CZ/Marco/Marco.h>

namespace CZ
{
struct MWlTouch
{
    // The seat has a touch screen or not anymore
    static void SetAvailable(wl_seat *seat, bool available) noexcept;

    /* The compositor took the finger that made the event, if any (e.g. to move the window): it may not tell
     * anything else about it */
    static void Taken(const CZInputEvent &event) noexcept;

    static void down(void *data, wl_touch *touch, UInt32 serial, UInt32 time, wl_surface *surface, Int32 id, wl_fixed_t x, wl_fixed_t y);
    static void up(void *data, wl_touch *touch, UInt32 serial, UInt32 time, Int32 id);
    static void motion(void *data, wl_touch *touch, UInt32 time, Int32 id, wl_fixed_t x, wl_fixed_t y);
    static void frame(void *data, wl_touch *touch);
    static void cancel(void *data, wl_touch *touch);
    static void shape(void *data, wl_touch *touch, Int32 id, wl_fixed_t major, wl_fixed_t minor);
    static void orientation(void *data, wl_touch *touch, Int32 id, wl_fixed_t orientation);

    static constexpr wl_touch_listener Listener
    {
        .down = down,
        .up = up,
        .motion = motion,
        .frame = frame,
        .cancel = cancel,
        .shape = shape,
        .orientation = orientation
    };
};
}

#endif // MWLTOUCH_H
