#include <CZ/Marco/Protocols/Wayland/MWlTouch.h>
#include <CZ/Marco/Private/MHelpTagPrivate.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/Events/CZTouchCancelEvent.h>
#include <CZ/Core/Events/CZTouchDownEvent.h>
#include <CZ/Core/Events/CZTouchFrameEvent.h>
#include <CZ/Core/Events/CZTouchMoveEvent.h>
#include <CZ/Core/Events/CZTouchUpEvent.h>
#include <vector>

using namespace CZ;

/* Kept here, not in MApp::wl, so MApp's layout (its ABI) stays the same */
static wl_touch *s_touch {};

static void Send(const CZEvent &event) noexcept
{
    CZCore::Get()->sendEvent(event, *AKApp::Get());
}

static void Cancel(Int32 id = -1) noexcept
{
    CZTouchCancelEvent e {};
    e.id = id;
    Send(e);
}

void MWlTouch::SetAvailable(wl_seat *seat, bool available) noexcept
{
    if (available == (s_touch != nullptr))
        return;

    if (available)
    {
        s_touch = wl_seat_get_touch(seat);
        wl_touch_add_listener(s_touch, &Listener, nullptr);
        return;
    }

    if (wl_touch_get_version(s_touch) >= WL_TOUCH_RELEASE_SINCE_VERSION)
        wl_touch_release(s_touch);
    else
        wl_touch_destroy(s_touch);

    s_touch = nullptr;
    Cancel();
}

void MWlTouch::Taken(const CZInputEvent &event) noexcept
{
    if (event.touchId)
        Cancel(*event.touchId);
}

void MWlTouch::down(void *, wl_touch *, UInt32 serial, UInt32 time, wl_surface *surface, Int32 id, wl_fixed_t x, wl_fixed_t y)
{
    // Destroyed while the event was on its way
    if (!surface)
        return;

    // Those on surfaces hidden meanwhile: the compositor may not tell when they are lifted
    std::vector<Int32> gone;

    for (const AKTouchPoint &point : AKApp::Get()->touch().points())
        if (const AKScene *scene { point.scene() }; scene && scene->window() && !scene->window()->mapped())
            gone.push_back(point.id());

    for (Int32 id : gone)
        Cancel(id);

    CZTouchDownEvent e {};
    e.serial = serial;
    e.ms = time;
    e.id = id;
    e.localPos = e.pos = { float(wl_fixed_to_double(x)), float(wl_fixed_to_double(y)) };

    MPopup::Imp::Pressed();
    CZCore::Get()->sendEvent(e, static_cast<MSurface*>(wl_surface_get_user_data(surface))->scene());
    MHelpTagInput::Pressed();
}

void MWlTouch::up(void *, wl_touch *, UInt32 serial, UInt32 time, Int32 id)
{
    CZTouchUpEvent e {};
    e.serial = serial;
    e.ms = time;
    e.id = id;
    Send(e);
}

void MWlTouch::motion(void *, wl_touch *, UInt32 time, Int32 id, wl_fixed_t x, wl_fixed_t y)
{
    CZTouchMoveEvent e {};
    e.ms = time;
    e.id = id;
    e.localPos = e.pos = { float(wl_fixed_to_double(x)), float(wl_fixed_to_double(y)) };
    Send(e);
}

void MWlTouch::frame(void *, wl_touch *)
{
    Send(CZTouchFrameEvent());
}

void MWlTouch::cancel(void *, wl_touch *)
{
    Cancel();
}

void MWlTouch::shape(void *, wl_touch *, Int32, wl_fixed_t, wl_fixed_t) {}
void MWlTouch::orientation(void *, wl_touch *, Int32, wl_fixed_t) {}
