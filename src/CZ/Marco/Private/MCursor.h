#ifndef MCURSOR_H
#define MCURSOR_H

#include <CZ/Marco/Marco.h>
#include <CZ/Core/CZCursorShape.h>
#include <CZ/skia/core/SkPoint.h>
#include <optional>

struct wl_surface;
struct wp_cursor_shape_device_v1;

namespace CZ
{
/* The cursor of a device (the pointer, or each tablet tool): the shape of the node under it, or the
 * image set with MApp::setCursorImage(). Only sent when it changes. */
class MCursor
{
public:
    MCursor() noexcept = default;
    MCursor(const MCursor &) = delete;
    MCursor &operator=(const MCursor &) = delete;
    virtual ~MCursor() noexcept;

    // The device entered a surface: its cursor is whatever it was until it's set
    void lost() noexcept { m_lost = true; }

    // Sends it if needed
    void update() noexcept;

protected:
    virtual wp_cursor_shape_device_v1 *shapes() noexcept = 0;
    virtual UInt32 enterSerial() const noexcept = 0;
    virtual void setSurface(wl_surface *surface, SkIPoint hotspot) noexcept = 0;

private:
    void setShape(std::optional<CZCursorShape> shape) noexcept;
    void setImage() noexcept;

    std::optional<CZCursorShape> m_shape; // The latest one sent, none if hidden (or nothing sent)
    wl_surface *m_surface { nullptr }; // Of the image. Each device needs its own
    UInt32 m_image { 0 }; // MApp::m_cursorImage of the one shown, 0 if a shape (or nothing) is
    bool m_lost { true };
};
}

#endif // MCURSOR_H
