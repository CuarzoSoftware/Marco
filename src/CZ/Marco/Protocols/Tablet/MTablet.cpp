#include <CZ/Marco/Protocols/Tablet/MTablet.h>
#include <CZ/Marco/Protocols/Tablet/tablet-v2-client.h>
#include <CZ/Marco/Protocols/CursorShape/cursor-shape-v1-client.h>
#include <CZ/Marco/Protocols/Wayland/MWlPointer.h>
#include <CZ/Marco/Private/MCursor.h>
#include <CZ/Marco/Private/MPointerInput.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZInputDevice.h>
#include <CZ/Core/CZTabletPadInfo.h>
#include <CZ/Core/CZTabletTool.h>
#include <CZ/Core/CZTabletToolSample.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/Events/CZTabletPadButtonEvent.h>
#include <CZ/Core/Events/CZTabletPadDialEvent.h>
#include <CZ/Core/Events/CZTabletPadModeEvent.h>
#include <CZ/Core/Events/CZTabletPadRingEvent.h>
#include <CZ/Core/Events/CZTabletPadStripEvent.h>
#include <algorithm>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace CZ;

namespace
{
    using Sample = CZTabletToolSample;

    class Tool final : public MCursor
    {
    public:
        explicit Tool(zwp_tablet_tool_v2 *proxy) noexcept;
        ~Tool() noexcept;

        // Pressed: another tool doesn't take the cursor from it
        bool held() const noexcept { return m_state.tipDown || !m_buttons.empty(); }
        bool inside() const noexcept { return m_surface; }
        void enter() noexcept;
        void leave() noexcept;
        void out() noexcept; // Leaves the cursor to another tool, or to the mouse

    private:
        struct Press
        {
            UInt32 serial;
            UInt32 button; // 0: the tip
            bool pressed;
        };

        // What came since the latest frame
        struct Frame
        {
            CZBitset<Sample::Axis> axes;
            std::vector<Press> presses;
            bool in { false };
            bool out { false };
        };

        template <class T> T makeEvent(CZBitset<Sample::Axis> changed = 0) const noexcept;
        void frame(UInt32 ms) noexcept;
        void press(const Press &press) noexcept;

        wp_cursor_shape_device_v1 *shapes() noexcept override;
        UInt32 enterSerial() const noexcept override { return m_enterSerial; }
        void setSurface(wl_surface *surface, SkIPoint hotspot) noexcept override
        {
            zwp_tablet_tool_v2_set_cursor(m_proxy, m_enterSerial, surface, hotspot.x(), hotspot.y());
        }

        zwp_tablet_tool_v2 *m_proxy;
        wp_cursor_shape_device_v1 *m_shapes { nullptr };

        // Known before done
        CZTabletTool::Type m_type { CZTabletTool::Pen };
        CZBitset<CZTabletTool::Capability> m_caps;
        UInt64 m_serial { 0 }, m_hardwareId { 0 };

        std::shared_ptr<CZInputDevice> m_device;
        CZWeak<MSurface> m_surface;
        SkPoint m_pos { 0.f, 0.f };
        UInt32 m_enterSerial { 0 }, m_downSerial { 0 }, m_ms { 0 };
        std::unordered_set<UInt32> m_buttons;
        Sample m_state;
        Frame m_frame;

        static const zwp_tablet_tool_v2_listener Listener;
    };

    // Never destroyed: the display is gone by then
    std::vector<std::unique_ptr<Tool>> &Tools() noexcept
    {
        static auto *tools { new std::vector<std::unique_ptr<Tool>>() };
        return *tools;
    }

    Tool *Active { nullptr }; // The one with the cursor

    /* ----------------------------------------- Tablets ----------------------------------------- */

    using Device = std::shared_ptr<CZInputDevice>;

    // Never destroyed, like Tools()
    std::vector<Device> &PluggedDevices() noexcept
    {
        static auto *devices { new std::vector<Device>() };
        return *devices;
    }

    void Plugged(const Device &device) noexcept
    {
        PluggedDevices().emplace_back(device);
        MApp::Get()->onTabletDevicesChanged.notify();
    }

    void Unplugged(const Device &device) noexcept
    {
        if (std::erase(PluggedDevices(), device) != 0)
            MApp::Get()->onTabletDevicesChanged.notify();
    }

    Device &DeviceOf(void *data) noexcept { return *static_cast<Device*>(data); }

    const zwp_tablet_v2_listener TabletListener
    {
        .name = [](void *data, zwp_tablet_v2 *, const char *name) { DeviceOf(data)->name = name; },
        .id = [](void *data, zwp_tablet_v2 *, UInt32 vendor, UInt32 product)
        {
            DeviceOf(data)->vendorId = vendor;
            DeviceOf(data)->productId = product;
        },
        .path = [](void *data, zwp_tablet_v2 *, const char *path) { DeviceOf(data)->path = path; },
        .done = [](void *data, zwp_tablet_v2 *) { Plugged(DeviceOf(data)); },
        .removed = [](void *data, zwp_tablet_v2 *tablet)
        {
            zwp_tablet_v2_destroy(tablet);
            const std::unique_ptr<Device> device { static_cast<Device*>(data) };
            Unplugged(*device);
        },
        .bustype = [](void *data, zwp_tablet_v2 *, UInt32 bus) { DeviceOf(data)->busType = bus; }
    };

    /* ------------------------------------------- Pads ------------------------------------------ */

    class Pad final
    {
    public:
        explicit Pad(zwp_tablet_pad_v2 *proxy) noexcept;
        ~Pad() noexcept;
        Pad(const Pad&) = delete;
        Pad &operator=(const Pad&) = delete;

    private:
        struct Group;

        // A ring, strip or dial, with what came since its latest frame
        template <class Proxy, class Event>
        struct Control
        {
            Group *group;
            Proxy *proxy;
            UInt32 index { 0 }; // In the pad, known in done()
            Event event {};
            bool changed { false };
            bool touched { false }; // By a finger that wasn't lifted

            void frame(UInt32 ms) noexcept;
        };

        using Ring = Control<zwp_tablet_pad_ring_v2, CZTabletPadRingEvent>;
        using Strip = Control<zwp_tablet_pad_strip_v2, CZTabletPadStripEvent>;
        using Dial = Control<zwp_tablet_pad_dial_v2, CZTabletPadDialEvent>;

        struct Group
        {
            Pad *pad;
            zwp_tablet_pad_group_v2 *proxy;
            UInt32 index;
            CZTabletPadInfo::Group info;
            UInt32 mode { 0 };
            UInt32 modeSerial { 0 };
            std::vector<std::unique_ptr<Ring>> rings;
            std::vector<std::unique_ptr<Strip>> strips;
            std::vector<std::unique_ptr<Dial>> dials;
        };

        void done() noexcept;
        void release() noexcept;
        void button(UInt32 ms, UInt32 button, bool pressed) noexcept;
        void send(const Group *group, CZTabletPadEvent &&event, UInt32 ms) noexcept;

        zwp_tablet_pad_v2 *m_proxy;
        std::shared_ptr<CZInputDevice> m_device { CZInputDevice::Make(CZInputDevice::TabletPad) };
        std::vector<std::unique_ptr<Group>> m_groups;
        std::unordered_set<UInt32> m_buttons; // Pressed
        UInt32 m_buttonCount { 0 };
        UInt32 m_ms { 0 };

        static const zwp_tablet_pad_v2_listener Listener;
        static const zwp_tablet_pad_group_v2_listener GroupListener;
        static const zwp_tablet_pad_ring_v2_listener RingListener;
        static const zwp_tablet_pad_strip_v2_listener StripListener;
        static const zwp_tablet_pad_dial_v2_listener DialListener;
    };

    // Never destroyed: the display is gone by then
    std::vector<std::unique_ptr<Pad>> &Pads() noexcept
    {
        static auto *pads { new std::vector<std::unique_ptr<Pad>>() };
        return *pads;
    }

    /* ------------------------------------------- Seat ------------------------------------------ */

    const zwp_tablet_seat_v2_listener SeatListener
    {
        .tablet_added = [](void *, zwp_tablet_seat_v2 *, zwp_tablet_v2 *tablet)
        {
            auto *device { new Device(CZInputDevice::Make(CZInputDevice::TabletTool)) };

            // Its pad will have it too
            static UInt64 lastGroup { 0 };
            (*device)->groupId = ++lastGroup;
            zwp_tablet_v2_add_listener(tablet, &TabletListener, device);
        },
        .tool_added = [](void *, zwp_tablet_seat_v2 *, zwp_tablet_tool_v2 *tool)
        {
            Tools().emplace_back(std::make_unique<Tool>(tool));
        },
        .pad_added = [](void *, zwp_tablet_seat_v2 *, zwp_tablet_pad_v2 *pad)
        {
            Pads().emplace_back(std::make_unique<Pad>(pad));
        }
    };

    /* ------------------------------------------- Pad ------------------------------------------- */

    const zwp_tablet_pad_v2_listener Pad::Listener
    {
        .group = [](void *data, zwp_tablet_pad_v2 *, zwp_tablet_pad_group_v2 *proxy)
        {
            auto &pad { *static_cast<Pad*>(data) };
            auto &group { pad.m_groups.emplace_back(std::make_unique<Group>()) };
            group->pad = &pad;
            group->proxy = proxy;
            group->index = pad.m_groups.size() - 1;
            zwp_tablet_pad_group_v2_add_listener(proxy, &GroupListener, group.get());
        },
        .path = [](void *data, zwp_tablet_pad_v2 *, const char *path) { static_cast<Pad*>(data)->m_device->path = path; },
        .buttons = [](void *data, zwp_tablet_pad_v2 *, UInt32 count) { static_cast<Pad*>(data)->m_buttonCount = count; },
        .done = [](void *data, zwp_tablet_pad_v2 *) { static_cast<Pad*>(data)->done(); },
        .button = [](void *data, zwp_tablet_pad_v2 *, UInt32 time, UInt32 button, UInt32 state)
        {
            static_cast<Pad*>(data)->button(time, button, state == ZWP_TABLET_PAD_V2_BUTTON_STATE_PRESSED);
        },
        .enter = [](void *data, zwp_tablet_pad_v2 *, UInt32, zwp_tablet_v2 *tablet, wl_surface *)
        {
            // Now it's known which one it's part of
            if (tablet)
                static_cast<Pad*>(data)->m_device->groupId = DeviceOf(zwp_tablet_v2_get_user_data(tablet))->groupId;
        },
        .leave = [](void *data, zwp_tablet_pad_v2 *, UInt32, wl_surface *) { static_cast<Pad*>(data)->release(); },
        .removed = [](void *data, zwp_tablet_pad_v2 *)
        {
            const auto it { std::find_if(Pads().begin(), Pads().end(), [data](const auto &pad) { return pad.get() == data; }) };
            const std::unique_ptr<Pad> pad { std::move(*it) };
            Pads().erase(it);
            pad->release();
            Unplugged(pad->m_device);
        }
    };

    const zwp_tablet_pad_group_v2_listener Pad::GroupListener
    {
        .buttons = [](void *data, zwp_tablet_pad_group_v2 *, wl_array *buttons)
        {
            const auto *first { static_cast<const UInt32*>(buttons->data) };
            static_cast<Group*>(data)->info.buttons.assign(first, first + buttons->size / sizeof(UInt32));
        },
        .ring = [](void *data, zwp_tablet_pad_group_v2 *, zwp_tablet_pad_ring_v2 *proxy)
        {
            auto &group { *static_cast<Group*>(data) };
            auto &ring { group.rings.emplace_back(std::make_unique<Ring>(&group, proxy)) };
            zwp_tablet_pad_ring_v2_add_listener(proxy, &RingListener, ring.get());
        },
        .strip = [](void *data, zwp_tablet_pad_group_v2 *, zwp_tablet_pad_strip_v2 *proxy)
        {
            auto &group { *static_cast<Group*>(data) };
            auto &strip { group.strips.emplace_back(std::make_unique<Strip>(&group, proxy)) };
            zwp_tablet_pad_strip_v2_add_listener(proxy, &StripListener, strip.get());
        },
        .modes = [](void *data, zwp_tablet_pad_group_v2 *, UInt32 modes) { static_cast<Group*>(data)->info.modes = modes; },
        .done = [](void *, zwp_tablet_pad_group_v2 *) {},
        .mode_switch = [](void *data, zwp_tablet_pad_group_v2 *, UInt32 time, UInt32 serial, UInt32 mode)
        {
            auto &group { *static_cast<Group*>(data) };
            group.modeSerial = serial;

            // Also sent each time it enters a surface
            if (group.mode == mode)
                return;

            group.mode = mode;
            group.pad->send(&group, CZTabletPadModeEvent(), time);
        },
        .dial = [](void *data, zwp_tablet_pad_group_v2 *, zwp_tablet_pad_dial_v2 *proxy)
        {
            auto &group { *static_cast<Group*>(data) };
            auto &dial { group.dials.emplace_back(std::make_unique<Dial>(&group, proxy)) };
            zwp_tablet_pad_dial_v2_add_listener(proxy, &DialListener, dial.get());
        }
    };

    const zwp_tablet_pad_ring_v2_listener Pad::RingListener
    {
        .source = [](void *data, zwp_tablet_pad_ring_v2 *, UInt32 source)
        {
            static_cast<Ring*>(data)->event.source = CZTabletPadEvent::Source(source);
        },
        .angle = [](void *data, zwp_tablet_pad_ring_v2 *, wl_fixed_t degrees)
        {
            auto &ring { *static_cast<Ring*>(data) };
            ring.event.degrees = wl_fixed_to_double(degrees);
            ring.changed = true;
        },
        .stop = [](void *data, zwp_tablet_pad_ring_v2 *) { static_cast<Ring*>(data)->event.stopped = true; },
        .frame = [](void *data, zwp_tablet_pad_ring_v2 *, UInt32 time) { static_cast<Ring*>(data)->frame(time); }
    };

    const zwp_tablet_pad_strip_v2_listener Pad::StripListener
    {
        .source = [](void *data, zwp_tablet_pad_strip_v2 *, UInt32 source)
        {
            static_cast<Strip*>(data)->event.source = CZTabletPadEvent::Source(source);
        },
        .position = [](void *data, zwp_tablet_pad_strip_v2 *, UInt32 position)
        {
            auto &strip { *static_cast<Strip*>(data) };
            strip.event.pos = Float32(position) / 65535.f;
            strip.changed = true;
        },
        .stop = [](void *data, zwp_tablet_pad_strip_v2 *) { static_cast<Strip*>(data)->event.stopped = true; },
        .frame = [](void *data, zwp_tablet_pad_strip_v2 *, UInt32 time) { static_cast<Strip*>(data)->frame(time); }
    };

    const zwp_tablet_pad_dial_v2_listener Pad::DialListener
    {
        .delta = [](void *data, zwp_tablet_pad_dial_v2 *, Int32 value120)
        {
            auto &dial { *static_cast<Dial*>(data) };
            dial.event.delta120 += value120;
            dial.changed = true;
        },
        .frame = [](void *data, zwp_tablet_pad_dial_v2 *, UInt32 time) { static_cast<Dial*>(data)->frame(time); }
    };

    template <class Proxy, class Event>
    void Pad::Control<Proxy, Event>::frame(UInt32 ms) noexcept
    {
        Event e { std::exchange(event, {}) };
        const bool moved { std::exchange(changed, false) };

        if constexpr (requires { e.ring; })
            e.ring = index;
        else if constexpr (requires { e.strip; })
            e.strip = index;
        else
            e.dial = index;

        if constexpr (requires { e.stopped; })
        {
            // Its last position and the stop, in the same frame
            if (moved)
            {
                Event move { e };
                move.stopped = false;
                touched = e.source == CZTabletPadEvent::Finger;
                group->pad->send(group, std::move(move), ms);
            }

            if (e.stopped && touched)
            {
                touched = false;
                e.source = CZTabletPadEvent::Finger;
                group->pad->send(group, std::move(e), ms);
            }
        }
        else if (moved)
            group->pad->send(group, std::move(e), ms);
    }

    Pad::Pad(zwp_tablet_pad_v2 *proxy) noexcept : m_proxy(proxy)
    {
        zwp_tablet_pad_v2_add_listener(proxy, &Listener, this);
    }

    Pad::~Pad() noexcept
    {
        for (auto &group : m_groups)
        {
            for (auto &ring : group->rings)
                zwp_tablet_pad_ring_v2_destroy(ring->proxy);

            for (auto &strip : group->strips)
                zwp_tablet_pad_strip_v2_destroy(strip->proxy);

            for (auto &dial : group->dials)
                zwp_tablet_pad_dial_v2_destroy(dial->proxy);

            zwp_tablet_pad_group_v2_destroy(group->proxy);
        }

        zwp_tablet_pad_v2_destroy(m_proxy);
    }

    void Pad::done() noexcept
    {
        auto info { std::make_shared<CZTabletPadInfo>() };
        info->buttonCount = m_buttonCount;
        UInt32 rings { 0 }, strips { 0 }, dials { 0 };

        // The protocol doesn't number them: in the order they come
        for (auto &group : m_groups)
        {
            for (auto &ring : group->rings)
                group->info.rings.emplace_back(ring->index = rings++);

            for (auto &strip : group->strips)
                group->info.strips.emplace_back(strip->index = strips++);

            for (auto &dial : group->dials)
                group->info.dials.emplace_back(dial->index = dials++);

            info->groups.emplace_back(group->info);
        }

        m_device->padInfo = std::move(info);
        Plugged(m_device);
    }

    void Pad::send(const Group *group, CZTabletPadEvent &&event, UInt32 ms) noexcept
    {
        m_ms = ms;
        event.device = m_device;
        event.ms = ms;
        event.us = UInt64(ms) * 1000;

        if (group)
        {
            event.group = group->index;
            event.mode = group->mode;
            event.serial = group->modeSerial;
        }

        CZCore::Get()->sendEvent(event, *AKApp::Get());
    }

    void Pad::button(UInt32 ms, UInt32 button, bool pressed) noexcept
    {
        if (pressed ? !m_buttons.insert(button).second : m_buttons.erase(button) == 0)
            return;

        const auto group { std::find_if(m_groups.begin(), m_groups.end(), [button](const auto &group) {
            return std::find(group->info.buttons.begin(), group->info.buttons.end(), button) != group->info.buttons.end();
        }) };

        CZTabletPadButtonEvent e {};
        e.button = button;
        e.pressed = pressed;
        send(group == m_groups.end() ? nullptr : group->get(), std::move(e), ms);
    }

    // It left the surface: compositors may not send the releases
    void Pad::release() noexcept
    {
        while (!m_buttons.empty())
            button(m_ms, *m_buttons.begin(), false);

        const auto stop = [this](auto &control)
        {
            control->event = {};
            control->event.stopped = true;
            control->changed = false;
            control->frame(m_ms);
        };

        for (auto &group : m_groups)
        {
            for (auto &ring : group->rings)
                stop(ring);

            for (auto &strip : group->strips)
                stop(strip);
        }
    }

    /* ------------------------------------------- Tool ------------------------------------------ */

    Float32 Normalized(Int32 value) noexcept { return Float32(value) / 65535.f; }

    const zwp_tablet_tool_v2_listener Tool::Listener
    {
        .type = [](void *data, zwp_tablet_tool_v2 *, UInt32 type)
        {
            static_cast<Tool*>(data)->m_type = CZTabletTool::Type(type);
        },
        .hardware_serial = [](void *data, zwp_tablet_tool_v2 *, UInt32 hi, UInt32 lo)
        {
            static_cast<Tool*>(data)->m_serial = UInt64(hi) << 32 | lo;
        },
        .hardware_id_wacom = [](void *data, zwp_tablet_tool_v2 *, UInt32 hi, UInt32 lo)
        {
            static_cast<Tool*>(data)->m_hardwareId = UInt64(hi) << 32 | lo;
        },
        .capability = [](void *data, zwp_tablet_tool_v2 *, UInt32 capability)
        {
            auto &caps { static_cast<Tool*>(data)->m_caps };

            switch (capability)
            {
            case ZWP_TABLET_TOOL_V2_CAPABILITY_TILT:     caps.add(CZTabletTool::Tilt); break;
            case ZWP_TABLET_TOOL_V2_CAPABILITY_PRESSURE: caps.add(CZTabletTool::Pressure); break;
            case ZWP_TABLET_TOOL_V2_CAPABILITY_DISTANCE: caps.add(CZTabletTool::Distance); break;
            case ZWP_TABLET_TOOL_V2_CAPABILITY_ROTATION: caps.add(CZTabletTool::Rotation); break;
            case ZWP_TABLET_TOOL_V2_CAPABILITY_SLIDER:   caps.add(CZTabletTool::Slider); break;
            case ZWP_TABLET_TOOL_V2_CAPABILITY_WHEEL:    caps.add(CZTabletTool::Wheel); break;
            default: break;
            }
        },
        .done = [](void *data, zwp_tablet_tool_v2 *proxy)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.tool = CZTabletTool::Make(tool.m_type, tool.m_caps, tool.m_serial, tool.m_hardwareId,
                CZTabletTool::NativeHandleType::WlTabletTool, { .wlTabletTool = proxy });
        },
        .removed = [](void *data, zwp_tablet_tool_v2 *)
        {
            const auto it { std::find_if(Tools().begin(), Tools().end(), [data](const auto &tool) { return tool.get() == data; }) };
            const std::unique_ptr<Tool> tool { std::move(*it) };
            Tools().erase(it);
            tool->out();
        },
        .proximity_in = [](void *data, zwp_tablet_tool_v2 *, UInt32 serial, zwp_tablet_v2 *tablet, wl_surface *surface)
        {
            auto &tool { *static_cast<Tool*>(data) };

            // Out of a surface and into another in the same frame: one after the other
            if (tool.m_frame.out)
                tool.frame(tool.m_ms);

            tool.leave();
            tool.m_surface.reset();

            // Destroyed while the event was on its way
            if (!surface)
                return;

            tool.m_device = tablet ? DeviceOf(zwp_tablet_v2_get_user_data(tablet)) : nullptr;
            tool.m_surface.reset(static_cast<MSurface*>(wl_surface_get_user_data(surface)));
            tool.m_enterSerial = serial;
            tool.m_frame.in = true;
            tool.lost();
        },
        .proximity_out = [](void *data, zwp_tablet_tool_v2 *) { static_cast<Tool*>(data)->m_frame.out = true; },
        .down = [](void *data, zwp_tablet_tool_v2 *, UInt32 serial)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_downSerial = serial;
            tool.m_frame.presses.push_back({ serial, 0, true });
        },
        .up = [](void *data, zwp_tablet_tool_v2 *)
        {
            // It doesn't have a serial: the one of its press is still valid
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_frame.presses.push_back({ tool.m_downSerial, 0, false });
        },
        .motion = [](void *data, zwp_tablet_tool_v2 *, wl_fixed_t x, wl_fixed_t y)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_pos.set(wl_fixed_to_double(x), wl_fixed_to_double(y));
            tool.m_frame.axes.add(Sample::Position);
        },
        .pressure = [](void *data, zwp_tablet_tool_v2 *, UInt32 pressure)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.pressure = Normalized(pressure);
            tool.m_frame.axes.add(Sample::Pressure);
        },
        .distance = [](void *data, zwp_tablet_tool_v2 *, UInt32 distance)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.distance = Normalized(distance);
            tool.m_frame.axes.add(Sample::Distance);
        },
        .tilt = [](void *data, zwp_tablet_tool_v2 *, wl_fixed_t x, wl_fixed_t y)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.tilt.set(wl_fixed_to_double(x), wl_fixed_to_double(y));
            tool.m_frame.axes.add(Sample::Tilt);
        },
        .rotation = [](void *data, zwp_tablet_tool_v2 *, wl_fixed_t degrees)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.rotation = wl_fixed_to_double(degrees);
            tool.m_frame.axes.add(Sample::Rotation);
        },
        .slider = [](void *data, zwp_tablet_tool_v2 *, Int32 position)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.slider = Normalized(position);
            tool.m_frame.axes.add(Sample::Slider);
        },
        .wheel = [](void *data, zwp_tablet_tool_v2 *, wl_fixed_t degrees, Int32 clicks)
        {
            auto &tool { *static_cast<Tool*>(data) };
            tool.m_state.wheelDegrees += wl_fixed_to_double(degrees);
            tool.m_state.wheelClicks += clicks;
            tool.m_frame.axes.add(Sample::Wheel);
        },
        .button = [](void *data, zwp_tablet_tool_v2 *, UInt32 serial, UInt32 button, UInt32 state)
        {
            static_cast<Tool*>(data)->m_frame.presses.push_back({ serial, button, state == ZWP_TABLET_TOOL_V2_BUTTON_STATE_PRESSED });
        },
        .frame = [](void *data, zwp_tablet_tool_v2 *, UInt32 time) { static_cast<Tool*>(data)->frame(time); }
    };

    Tool::Tool(zwp_tablet_tool_v2 *proxy) noexcept : m_proxy(proxy)
    {
        m_state.tool = CZTabletTool::Make();
        zwp_tablet_tool_v2_add_listener(proxy, &Listener, this);
    }

    Tool::~Tool() noexcept
    {
        // Nodes may keep it
        m_state.tool->nativeHandleType = CZTabletTool::NativeHandleType::None;
        m_state.tool->nativeHandle = {};

        if (m_shapes)
            wp_cursor_shape_device_v1_destroy(m_shapes);

        zwp_tablet_tool_v2_destroy(m_proxy);
    }

    wp_cursor_shape_device_v1 *Tool::shapes() noexcept
    {
        if (!m_shapes)
            m_shapes = wp_cursor_shape_manager_v1_get_tablet_tool_v2(MApp::Get()->wl.cursorShapeManager, m_proxy);

        return m_shapes;
    }

    template <class T>
    T Tool::makeEvent(CZBitset<Sample::Axis> changed) const noexcept
    {
        auto pen { std::make_shared<Sample>(m_state) };
        pen->changedAxes = changed;

        if (!changed.has(Sample::Wheel))
        {
            pen->wheelDegrees = 0.f;
            pen->wheelClicks = 0;
        }

        T e {};
        e.device = m_device;
        e.pen = std::move(pen);
        e.ms = m_ms;
        e.us = UInt64(m_ms) * 1000;
        return e;
    }

    void Tool::enter() noexcept
    {
        if (Active == this || !m_surface)
            return;

        if (Active)
            Active->leave();

        Active = this;
        lost();

        auto proximity { makeEvent<CZTabletToolProximityEvent>() };
        proximity.in = true;
        CZCore::Get()->sendEvent(proximity, *AKApp::Get());

        if (!m_surface)
            return;

        auto e { makeEvent<CZTabletToolEnterEvent>(m_frame.axes) };
        e.serial = m_enterSerial;
        e.pos = m_pos;
        MPointerInput::Entered(e, *m_surface);
    }

    void Tool::leave() noexcept
    {
        if (Active != this)
            return;

        Active = nullptr;

        MPointerInput::Left(makeEvent<CZTabletToolLeaveEvent>());
        CZCore::Get()->sendEvent(makeEvent<CZTabletToolProximityEvent>(), *AKApp::Get());
    }

    void Tool::press(const Press &press) noexcept
    {
        if (press.button == 0)
            m_state.tipDown = press.pressed;
        else if (press.pressed)
            m_buttons.insert(press.button);
        else
            m_buttons.erase(press.button);

        // The one used takes the cursor
        if (press.pressed && (!Active || !Active->held()))
            enter();

        if (Active != this)
            return;

        if (press.button == 0)
        {
            auto e { makeEvent<CZTabletToolTipEvent>() };
            e.serial = press.serial;
            e.down = press.pressed;
            MPointerInput::Button(e, e.down);
        }
        else
        {
            auto e { makeEvent<CZTabletToolButtonEvent>() };
            e.serial = press.serial;
            e.button = press.button;
            e.pressed = press.pressed;
            MPointerInput::Button(e, e.pressed);
        }
    }

    void Tool::frame(UInt32 ms) noexcept
    {
        m_ms = ms;

        if (m_frame.in && (!Active || !Active->held()))
            enter(); // With the axes of the frame
        else if (Active == this && m_frame.axes.get() != 0)
        {
            auto e { makeEvent<CZTabletToolMoveEvent>(m_frame.axes) };
            e.pos = m_pos;
            MPointerInput::Moved(e);
        }

        m_state.wheelDegrees = 0.f;
        m_state.wheelClicks = 0;
        const Frame frame { std::exchange(m_frame, {}) };

        for (const Press &p : frame.presses)
            press(p);

        if (frame.out)
            out();
    }

    void Tool::out() noexcept
    {
        // Both are released when it leaves
        m_state.tipDown = false;
        m_buttons.clear();
        m_surface.reset();

        if (Active != this)
            return;

        leave();

        // Another one may still be there, or the mouse
        const auto other { std::find_if(Tools().begin(), Tools().end(), [](const auto &tool) { return tool->inside(); }) };

        if (other != Tools().end())
            (*other)->enter();
        else
            MWlPointer::Restore();
    }
}

void MTablet::MakeSeat() noexcept
{
    auto app { MApp::Get() };

    if (!app->wl.tabletManager || !app->wl.seat || app->wl.tabletSeat)
        return;

    app->wl.tabletSeat.set(zwp_tablet_manager_v2_get_tablet_seat(app->wl.tabletManager, app->wl.seat));
    zwp_tablet_seat_v2_add_listener(app->wl.tabletSeat, &SeatListener, nullptr);
}

const std::vector<std::shared_ptr<CZInputDevice>> &MTablet::Devices() noexcept
{
    return PluggedDevices();
}

MCursor *MTablet::ActiveCursor() noexcept
{
    return Active;
}
