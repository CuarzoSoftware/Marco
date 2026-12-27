#include <CZ/Marco/Private/MCursor.h>
#include <CZ/Marco/Protocols/CursorShape/cursor-shape-v1-client.h>
#include <CZ/Marco/MApp.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>

using namespace CZ;

MCursor::~MCursor() noexcept
{
    if (m_surface)
        wl_surface_destroy(m_surface);
}

void MCursor::setShape(std::optional<CZCursorShape> shape) noexcept
{
    if (shape)
        wp_cursor_shape_device_v1_set_shape(shapes(), enterSerial(), UInt32(*shape));
    else
        setSurface(nullptr, { 0, 0 });

    m_shape = shape;
}

void MCursor::setImage() noexcept
{
    auto app { MApp::Get() };

    if (!m_surface)
        m_surface = wl_compositor_create_surface(app->wl.compositor);

    if (!m_surface)
        return;

    wl_surface_set_buffer_scale(m_surface, app->m_cursorScale);
    wl_surface_attach(m_surface, app->m_cursorBuffer, 0, 0);
    wl_surface_damage_buffer(m_surface, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(m_surface);
    setSurface(m_surface, app->m_cursorHotspot);
    m_image = app->m_cursorImage;
}

void MCursor::update() noexcept
{
    auto app { MApp::Get() };
    auto kay { AKApp::Get() };
    const AKNode *node { kay->pointer().focus() ? kay->pointer().focus()->pointerFocus() : nullptr };

    // An image set by the app (MApp::setCursorImage()) instead of the focused node's shape
    if (node && app->m_cursorImage)
    {
        if (m_lost || m_image != app->m_cursorImage)
        {
            setImage();
            m_lost = false;
        }
        return;
    }

    // Back from an image: whatever follows is sent again
    const bool again { m_image != 0 || (node && m_lost) };
    m_image = 0;

    if (node)
        m_lost = false;

    const std::optional<CZCursorShape> shape { node ? node->cursor() : CZCursorShape::Default };

    if (again || m_shape != shape)
        setShape(shape);
}
