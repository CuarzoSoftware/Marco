#include <CZ/Marco/Protocols/PointerGestures/MPointerGestures.h>
#include <CZ/Marco/Protocols/PointerGestures/pointer-gestures-unstable-v1-client.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/Events/CZPointerPinchBeginEvent.h>
#include <CZ/Core/Events/CZPointerPinchUpdateEvent.h>
#include <CZ/Core/Events/CZPointerPinchEndEvent.h>
#include <CZ/Core/Events/CZPointerSwipeBeginEvent.h>
#include <CZ/Core/Events/CZPointerSwipeUpdateEvent.h>
#include <CZ/Core/Events/CZPointerSwipeEndEvent.h>
#include <algorithm>

using namespace CZ;

/* Kept here, not in MApp::wl, so MApp's layout (its ABI) stays the same */
static zwp_pointer_gestures_v1 *s_gestures {};
static zwp_pointer_gesture_pinch_v1 *s_pinch {};
static zwp_pointer_gesture_swipe_v1 *s_swipe {};
static UInt32 s_pinchFingers {}, s_swipeFingers {};

static void Send(const CZEvent &e) noexcept
{
    // AKApp hands pointer events to the scene with the pointer focus (see AKScene::event())
    if (auto app { AKApp::Get() })
        CZCore::Get()->sendEvent(e, *app);
}

static const zwp_pointer_gesture_pinch_v1_listener PinchListener {
    .begin = [](void *, zwp_pointer_gesture_pinch_v1 *, UInt32, UInt32, wl_surface *, UInt32 fingers) {
        s_pinchFingers = fingers;
        CZPointerPinchBeginEvent e {};
        e.fingers = fingers;
        Send(e);
    },
    .update = [](void *, zwp_pointer_gesture_pinch_v1 *, UInt32, wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t scale, wl_fixed_t rotation) {
        CZPointerPinchUpdateEvent e {};
        e.fingers = s_pinchFingers;
        e.delta = SkPoint::Make(float(wl_fixed_to_double(dx)), float(wl_fixed_to_double(dy)));
        e.deltaUnaccelerated = e.delta;
        e.scale = float(wl_fixed_to_double(scale));
        e.rotation = float(wl_fixed_to_double(rotation));
        Send(e);
    },
    .end = [](void *, zwp_pointer_gesture_pinch_v1 *, UInt32, UInt32, Int32 cancelled) {
        CZPointerPinchEndEvent e {};
        e.fingers = s_pinchFingers;
        e.cancelled = cancelled != 0;
        Send(e);
    }
};

static const zwp_pointer_gesture_swipe_v1_listener SwipeListener {
    .begin = [](void *, zwp_pointer_gesture_swipe_v1 *, UInt32, UInt32, wl_surface *, UInt32 fingers) {
        s_swipeFingers = fingers;
        CZPointerSwipeBeginEvent e {};
        e.fingers = fingers;
        Send(e);
    },
    .update = [](void *, zwp_pointer_gesture_swipe_v1 *, UInt32, wl_fixed_t dx, wl_fixed_t dy) {
        CZPointerSwipeUpdateEvent e {};
        e.fingers = s_swipeFingers;
        e.delta = SkPoint::Make(float(wl_fixed_to_double(dx)), float(wl_fixed_to_double(dy)));
        e.deltaUnaccelerated = e.delta;
        Send(e);
    },
    .end = [](void *, zwp_pointer_gesture_swipe_v1 *, UInt32, UInt32, Int32 cancelled) {
        CZPointerSwipeEndEvent e {};
        e.fingers = s_swipeFingers;
        e.cancelled = cancelled != 0;
        Send(e);
    }
};

// Both the global and the pointer are needed (either may come first)
static void MakeGestures() noexcept
{
    auto app { MApp::Get() };

    if (!s_gestures || !app || !app->wl.pointer || s_pinch)
        return;

    s_pinch = zwp_pointer_gestures_v1_get_pinch_gesture(s_gestures, app->wl.pointer);

    if (s_pinch)
        zwp_pointer_gesture_pinch_v1_add_listener(s_pinch, &PinchListener, nullptr);

    s_swipe = zwp_pointer_gestures_v1_get_swipe_gesture(s_gestures, app->wl.pointer);

    if (s_swipe)
        zwp_pointer_gesture_swipe_v1_add_listener(s_swipe, &SwipeListener, nullptr);
}

bool MPointerGestures::Bind(wl_registry *registry, UInt32 name, const char *interface, UInt32 version) noexcept
{
    if (s_gestures || strcmp(interface, zwp_pointer_gestures_v1_interface.name) != 0)
        return false;

    s_gestures = static_cast<zwp_pointer_gestures_v1*>(
        wl_registry_bind(registry, name, &zwp_pointer_gestures_v1_interface, std::min(version, 1u)));
    MakeGestures();
    return true;
}

void MPointerGestures::PointerCreated() noexcept
{
    MakeGestures();
}
