#include <CZ/Marco/Private/MCursor.h>
#include <CZ/Marco/Private/MPointerInput.h>
#include <CZ/Marco/Protocols/Tablet/MTablet.h>
#include <CZ/Marco/Protocols/Wayland/MWlPointer.h>
#include <CZ/Marco/Protocols/CursorShape/cursor-shape-v1-client.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZCore.h>

using namespace CZ;

namespace
{
    class PointerCursor final : public MCursor
    {
        wp_cursor_shape_device_v1 *shapes() noexcept override { return MApp::Get()->wl.cursorShapePointer; }
        UInt32 enterSerial() const noexcept override { return AKApp::Get()->pointer().history().enter.serial; }
        void setSurface(wl_surface *surface, SkIPoint hotspot) noexcept override
        {
            wl_pointer_set_cursor(MApp::Get()->wl.pointer, enterSerial(), surface, hotspot.x(), hotspot.y());
        }
    };

    PointerCursor &Cursor() noexcept
    {
        static auto *cursor { new PointerCursor() }; // Never destroyed: the display is gone by then
        return *cursor;
    }

    // Where the pointer is, also while a tablet tool has the cursor (see Restore())
    CZWeak<MSurface> Focus;
    SkPoint Pos { 0.f, 0.f };
    UInt32 EnterSerial { 0 };
}

void MWlPointer::Restore() noexcept
{
    if (!Focus || AKApp::Get()->pointer().focus())
        return;

    Cursor().lost();

    CZPointerEnterEvent e {};
    e.pos = Pos;
    e.serial = EnterSerial;
    MPointerInput::Entered(e, *Focus);
}

void MWlPointer::enter(void *data, wl_pointer *pointer, UInt32 serial, wl_surface *surface, wl_fixed_t x, wl_fixed_t y)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    // Destroyed while the event was on its way
    if (!surface)
        return;

    Focus.reset(static_cast<MSurface*>(wl_surface_get_user_data(surface)));
    Pos.set(wl_fixed_to_double(x), wl_fixed_to_double(y));
    EnterSerial = serial;
    Cursor().lost();

    CZPointerEnterEvent e {};
    e.pos = Pos;
    e.serial = serial;
    MPointerInput::Entered(e, *Focus);
}

void MWlPointer::leave(void *data, wl_pointer *pointer, UInt32 serial, wl_surface *surface)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    Focus.reset();

    if (!surface) return;

    CZPointerLeaveEvent e {};
    e.serial = serial;
    MPointerInput::Left(e);
}

void MWlPointer::motion(void *data, wl_pointer *pointer, UInt32 time, wl_fixed_t x, wl_fixed_t y)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)
    CZ_UNUSED(time)

    Pos.set(wl_fixed_to_double(x), wl_fixed_to_double(y));
    Restore();

    CZPointerMoveEvent e {};
    e.pos = Pos;
    MPointerInput::Moved(e);
}

void MWlPointer::button(void *data, wl_pointer *pointer, UInt32 serial, UInt32 time, UInt32 button, UInt32 state)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)
    CZ_UNUSED(time)

    if (state == WL_POINTER_BUTTON_STATE_PRESSED)
        Restore();

    CZPointerButtonEvent e {};
    e.serial = serial;
    e.button = button;
    e.pressed = state == WL_POINTER_BUTTON_STATE_PRESSED;
    MPointerInput::Button(e, e.pressed);
}

void MWlPointer::axis(void *data, wl_pointer *pointer, UInt32 time, UInt32 axis, wl_fixed_t value)
{
    CZ_UNUSED(time)
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    auto app { MApp::Get() };

    if (wl_pointer_get_version(pointer) >= 5)
    {
        if (!app->m_pendingScrollEvent)
            app->m_pendingScrollEvent = CZPointerScrollEvent();

        auto &e { app->m_pendingScrollEvent };

        if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
        {
            e->hasX = true;
            e->axes.fX = wl_fixed_to_double(value);
        }
        else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        {
            e->hasY = true;
            e->axes.fY = wl_fixed_to_double(value);
        }
    }

    // Version < 5: No frame and discrete events
    else
    {
        CZPointerScrollEvent e {};
        e.source = CZPointerScrollEvent::Continuous;

        if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
        {
            e.hasX = true;
            e.axes.fX = wl_fixed_to_double(value);
        }
        else
        {
            e.hasY = true;
            e.axes.fY = wl_fixed_to_double(value);
        }

        CZCore::Get()->sendEvent(e, *AKApp::Get());
    }
}

void MWlPointer::frame(void *data, wl_pointer *pointer)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        return;

    Restore();
    CZCore::Get()->sendEvent(*app->m_pendingScrollEvent, *AKApp::Get());
    app->m_pendingScrollEvent = std::nullopt;
}

void MWlPointer::axis_source(void *data, wl_pointer *pointer, UInt32 axis_source)
{
    CZ_UNUSED(data)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        app->m_pendingScrollEvent = CZPointerScrollEvent();

    if (wl_pointer_get_version(pointer) < 8 && axis_source == WL_POINTER_AXIS_SOURCE_WHEEL)
        app->m_pendingScrollEvent->source = CZPointerScrollEvent::WheelLegacy;
    else
        app->m_pendingScrollEvent->source = (CZPointerScrollEvent::Source)axis_source;
}

void MWlPointer::axis_stop(void *data, wl_pointer *pointer, UInt32 time, UInt32 axis)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)
    CZ_UNUSED(time)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        app->m_pendingScrollEvent = CZPointerScrollEvent();

    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
    {
        app->m_pendingScrollEvent->hasX = true;
        app->m_pendingScrollEvent->axes.fX = 0;
    }
    else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
    {
        app->m_pendingScrollEvent->hasY = true;
        app->m_pendingScrollEvent->axes.fY = 0;
    }
}

void MWlPointer::axis_discrete(void *data, wl_pointer *pointer, UInt32 axis, Int32 discrete)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        app->m_pendingScrollEvent = CZPointerScrollEvent();

    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
    {
        app->m_pendingScrollEvent->hasX = true;
        app->m_pendingScrollEvent->axesDiscrete.fX = discrete;
    }
    else
    {
        app->m_pendingScrollEvent->hasY = true;
        app->m_pendingScrollEvent->axesDiscrete.fY = discrete;
    }
}

void MWlPointer::axis_value120(void *data, wl_pointer *pointer, UInt32 axis, Int32 value120)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        app->m_pendingScrollEvent = CZPointerScrollEvent();

    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
    {
        app->m_pendingScrollEvent->hasX = true;
        app->m_pendingScrollEvent->axesDiscrete.fX = value120;
    }
    else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
    {
        app->m_pendingScrollEvent->hasY = true;
        app->m_pendingScrollEvent->axesDiscrete.fY = value120;
    }
}

void MWlPointer::axis_relative_direction(void *data, wl_pointer *pointer, UInt32 axis, UInt32 direction)
{
    CZ_UNUSED(data)
    CZ_UNUSED(pointer)

    auto app { MApp::Get() };

    if (!app->m_pendingScrollEvent)
        app->m_pendingScrollEvent = CZPointerScrollEvent();

    if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL)
        app->m_pendingScrollEvent->relativeDirectionX = (CZPointerScrollEvent::RelativeDirection)direction;
    else if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        app->m_pendingScrollEvent->relativeDirectionY = (CZPointerScrollEvent::RelativeDirection)direction;
}

void MWlPointer::SetCursorFromFocus() noexcept
{
    if (MCursor *cursor { MTablet::ActiveCursor() })
        cursor->update();
    else if (!AKApp::Get()->touch().hasPointer()) // A finger has no cursor: the pointer keeps its own
        Cursor().update();
}
