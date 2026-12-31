#include <CZ/Marco/Private/MSurfacePrivate.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/MTheme.h>
#include <CZ/Marco/Roles/MSubsurface.h>
#include <CZ/Marco/Private/MSubsurfacePrivate.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Core/Utils/CZRegionUtils.h>
#include <CZ/Core/CZSafeEventQueue.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Ream/RSurface.h>
#include <CZ/Ream/WL/RWLSwapchain.h>
#include <CZ/Ream/RImage.h>
#include <CZ/AK/Events/AKVibrancyEvent.h>
#include <CZ/AK/AKTheme.h>

#include <CZ/Marco/Protocols/LvrSvgPath/lvr-svg-path-client.h>
#include <CZ/skia/utils/SkParsePath.h>

using namespace CZ;

// The window background of its color scheme (white, dark gray) unless setColor() says otherwise
MSurface::MSurface(Role role) noexcept : CZ::AKSolidColor(AKTheme::WindowBackground)
{
    auto app { MApp::Get() };
    userCaps.add(UCWindowMove);
    m_imp = std::make_unique<Imp>(*this);
    imp()->scene = AKScene::Make();
    imp()->scene->m_win->window = this;
    imp()->role = role;
    imp()->createSurface();

    imp()->appLink = app->m_surfaces.size();
    app->m_surfaces.push_back(this);

    // The app's color scheme: the surface (and every node added to it) adopts it from the root.
    rootNode()->setColorScheme(app->colorScheme());
    setParent(rootNode());
    enableChildrenClipping(true);

    // Rounded-corner masks: children of root rendered right after the central node (content) and
    // before any decorations, so their DstIn rounds the content without carving the shadow. They
    // are positioned/sized per corner in updateBorderRadiusMasks() and hidden until a radius is set.
    for (int i = 0; i < 4; i++)
    {
        imp()->cornerRadius[i].setParent(rootNode());
        imp()->cornerRadius[i].layout().setPositionType(YGPositionTypeAbsolute);
        imp()->cornerRadius[i].enableCustomBlendFunc(true);
        imp()->cornerRadius[i].enableAutoDamage(false);
        imp()->cornerRadius[i].setCustomBlendMode(RBlendMode::DstIn);
        imp()->cornerRadius[i].setVisible(false);
    }
    imp()->cornerRadius[0].setSrcTransform(CZTransform::Normal);     // TL
    imp()->cornerRadius[1].setSrcTransform(CZTransform::Rotated90);  // TR
    imp()->cornerRadius[2].setSrcTransform(CZTransform::Rotated180); // BR
    imp()->cornerRadius[3].setSrcTransform(CZTransform::Rotated270); // BL

    imp()->target = scene().makeTarget();
    scene().setRoot(rootNode());

    target()->onMarkedDirty.subscribe(this, [this](CZ::AKTarget&){
        update();
    });

    app->onScreenUnplugged.subscribe(this, [this](MScreen &screen){
        Imp::wl_surface_leave(this, wlSurface(), screen.wlOutput());
    });
}

MSurface::~MSurface()
{
    while (!subSurfaces().empty())
        subSurfaces().back()->setParent(nullptr);

    auto app { MApp::Get() };
    const size_t i { imp()->appLink };
    app->m_surfaces[i] = app->m_surfaces.back();
    app->m_surfaces[i]->imp()->appLink = i;
    app->m_surfaces.pop_back();
    imp()->resizeBuffer({0, 0});

    if (wlCallback())
    {
        wl_callback_destroy(wlCallback());
        imp()->wlCallback = nullptr;
    }

    if (imp()->invisibleRegion)
    {
        lvr_invisible_region_destroy(imp()->invisibleRegion);
        imp()->invisibleRegion = nullptr;
    }

    // Its listener points to this surface: events still on their way (e.g. a configure) would
    // reach freed memory if the proxy outlived it (windows destroyed while the app keeps running)
    if (imp()->backgroundBlur)
    {
        lvr_background_blur_destroy(imp()->backgroundBlur);
        imp()->sentBlurMaskSVG.clear();
        imp()->backgroundBlur = nullptr;
    }

    if (imp()->wlViewport)
    {
        wp_viewport_destroy(imp()->wlViewport);
        imp()->wlViewport = nullptr;
    }

    if (wlSurface())
    {
        wl_surface_destroy(wlSurface());
        imp()->wlSurface = nullptr;
    }

    notifyDestruction();

    // This node and the scene's AKTarget are destroyed in the wrong order otherwise: m_imp (which
    // owns the scene, its target and rootNode) dies before the AKNode base, whose destructor then
    // detaches the remaining children and itself, damaging the already freed target. Detach them
    // while the target is still alive.
    while (!children().empty())
        children().back()->setParent(nullptr);

    setParent(nullptr);
}

MSurface::Role MSurface::role() noexcept
{
    return imp()->role;
}

Int32 MSurface::scale() noexcept
{
    return imp()->scale;
}

SkISize MSurface::surfaceSize() const noexcept
{
    return imp()->size;
}

SkISize MSurface::bufferSize() const noexcept
{
    return imp()->swapchain ? imp()->swapchain->size() : SkISize(0, 0);
}

const std::set<MScreen *> &MSurface::screens() const noexcept
{
    return imp()->screens;
}

void MSurface::setMapped(bool mapped) noexcept
{
    if (imp()->flags.has(Imp::UserMapped) == mapped)
        return;

    imp()->flags.setFlag(Imp::UserMapped, mapped);
    update();
}

bool MSurface::mapped() const noexcept
{
    return imp()->flags.has(Imp::Mapped);
}

void MSurface::update(bool force) noexcept
{
    imp()->flags.add(Imp::PendingUpdate);

    if (force)
        imp()->flags.add(Imp::ForceUpdate);

    MApp::Get()->update();
}

static void SetYGSize(YGNodeRef node, bool width, YGValue value) noexcept
{
    switch (value.unit)
    {
    case YGUnitAuto:
        width ? YGNodeStyleSetWidthAuto(node) : YGNodeStyleSetHeightAuto(node);
        break;
    case YGUnitPercent:
        width ? YGNodeStyleSetWidthPercent(node, value.value) : YGNodeStyleSetHeightPercent(node, value.value);
        break;
    default:
        width ? YGNodeStyleSetWidth(node, value.value) : YGNodeStyleSetHeight(node, value.value);
        break;
    }
}

SkISize MSurface::minContentSize() noexcept
{
    /* Through Yoga directly: the AKLayout setters would mark the surface changed (a repaint and
     * another update) for a size that's set back right away. Called on each update (e.g. by MMenu),
     * that kept the loop from ever sleeping and the surface repainting on every frame. */
    YGNodeRef node { layout().ygNode() };
    const YGValue width { layout().width() };
    const YGValue height { layout().height() };
    YGNodeStyleSetWidthAuto(node);
    YGNodeStyleSetHeightAuto(node);
    rootNode()->layout().calculate();
    const SkISize contentSize { SkISize::Make(layout().calculatedWidth(), layout().calculatedHeight()) };
    SetYGSize(node, true, width);
    SetYGSize(node, false, height);
    rootNode()->layout().calculate();
    return contentSize;
}

const std::list<MSubsurface *> &MSurface::subSurfaces() const noexcept
{
    return imp()->subSurfaces;
}

AKScene &MSurface::scene() const noexcept
{
    return *imp()->scene;
}

std::shared_ptr<AKTarget> MSurface::target() const noexcept
{
    return imp()->target;
}

AKNode *MSurface::rootNode() const noexcept
{
    return &imp()->root;
}

void MSurface::setDecorations(std::unique_ptr<MDecorations> decorations) noexcept
{
    if (imp()->decorations == decorations) return;

    if (imp()->decorations) // Unbind
        imp()->decorations->setSurface(nullptr);

    imp()->decorations = std::move(decorations);

    if (imp()->decorations) // Bind
        imp()->decorations->setSurface(this);

    syncDecorationsMargins();
    addChange(CHDecorationMargins);
    decorationsChanged();
    update(true);
}

void MSurface::decorationsChanged() noexcept {}

MDecorations *MSurface::decorations() const noexcept
{
    return imp()->decorations.get();
}

bool MSurface::decorationsEnabled() const noexcept
{
    return imp()->flags.has(Imp::DecorationsEnabled);
}

void MSurface::enableDecorations(bool enabled) noexcept
{
    if (decorationsEnabled() == enabled)
        return;

    imp()->flags.setFlag(Imp::DecorationsEnabled, enabled);
    syncDecorationsMargins();
    update(true);
}

bool MSurface::decorationsActive() const noexcept
{
    return imp()->decorations && decorationsEnabled();
}

bool MSurface::ShouldUpdate(MSurface &window) noexcept
{
    if (window.wlCallback() && !window.imp()->flags.has(MSurface::Imp::ForceUpdate))
        return false;

    window.imp()->flags.remove(MSurface::Imp::ForceUpdate);
    return true;
}

SkISize MSurface::CalculatedSize(MSurface &window) noexcept
{
    SkISize newSize {
        SkScalarFloorToInt(window.layout().calculatedWidth() + window.layout().calculatedMargin(YGEdgeLeft) + window.layout().calculatedMargin(YGEdgeRight)),
        SkScalarFloorToInt(window.layout().calculatedHeight() + window.layout().calculatedMargin(YGEdgeTop) + window.layout().calculatedMargin(YGEdgeBottom))
    };

    if (newSize.fWidth < 8) newSize.fWidth = 8;
    if (newSize.fHeight < 8) newSize.fHeight = 8;
    return newSize;
}

const CZBorderRadius &MSurface::borderRadius() const noexcept
{
    return imp()->borderRadius;
}

void MSurface::setBorderRadius(const CZBorderRadius &borderRadius) noexcept
{
    if (imp()->borderRadius == borderRadius)
        return;

    imp()->borderRadius = borderRadius;

    addChange(CHBorderRadius);
    updateBorderRadiusMasks();
    onBorderRadiusChanged.notify();
    update(true);
}

wl_surface *MSurface::wlSurface() const noexcept
{
    return imp()->wlSurface;
}

wl_callback *MSurface::wlCallback() const noexcept
{
    return imp()->wlCallback;
}

wp_viewport *MSurface::wlViewport() const noexcept
{
    return imp()->wlViewport;
}

lvr_invisible_region *MSurface::wlInvisibleRegion() const noexcept
{
    return imp()->invisibleRegion;
}

AKVibrancyState MSurface::vibrancyState() const noexcept
{
    return imp()->vibrancyState;
}

void MSurface::vibrancyEvent(const AKVibrancyEvent &event)
{
    CZSafeEventQueue queue;
    AKNode::Iterator it { bottommostLeftChild() };

    while (!it.done())
    {
        if (it.node() != this)
            queue.addEvent(event.copy(), (AKObject&)(*it.node()));

        it.next();
    }

    queue.dispatch();
    onVibrancyChanged.notify(event);
}

void MSurface::onUpdate() noexcept
{
    if (imp()->tmpFlags.has(Imp::PreferredScaleChanged))
    {
        imp()->scale = imp()->preferredBufferScale;
        imp()->tmpFlags.add(Imp::ScaleChanged);
    }
    else if (imp()->preferredBufferScale == -1 && imp()->tmpFlags.has(Imp::ScreensChanged))
    {
        Int32 maxScale { 1 };

        for (const auto &screen : imp()->screens)
            if (screen->props().scale > maxScale)
                maxScale = screen->props().scale;

        if (maxScale != scale())
        {
            imp()->scale = maxScale;
            imp()->tmpFlags.add(Imp::ScaleChanged);
        }
    }

    // Corner masks are raster images baked at the surface scale; refresh them when it changes.
    if (imp()->tmpFlags.has(Imp::ScaleChanged))
        updateBorderRadiusMasks();
}

void MSurface::colorSchemeEvent(const CZColorSchemeEvent &event)
{
    AKSolidColor::colorSchemeEvent(event);
    imp()->updateBlurColorScheme();                    // inform the compositor via the blur protocol
}

bool MSurface::event(const CZEvent &event) noexcept
{
    if (event.type() == CZEvent::Type::Vibrancy)
    {
        vibrancyEvent((const AKVibrancyEvent&)event);
        return true;
    }

    return AKSolidColor::event(event);
}

void MSurface::setBlurMaterial(const std::optional<MBlurMaterial> &material) noexcept
{
    if (imp()->blurMaterial == material)
        return;

    imp()->blurMaterial = material;
    imp()->updateBlurMaterial(true);
}

const std::optional<MBlurMaterial> &MSurface::blurMaterial() const noexcept
{
    return imp()->blurMaterial;
}

void MSurface::setBlurOpacity(SkScalar opacity) noexcept
{
    opacity = std::clamp(opacity, 0.f, 1.f);

    if (imp()->blurOpacity == opacity)
        return;

    imp()->blurOpacity = opacity;
    imp()->updateBlurOpacity(true);
}

SkScalar MSurface::blurOpacity() const noexcept
{
    return imp()->blurOpacity;
}

void MSurface::HandleBackgroundBlur(MSurface &window) noexcept
{
    auto app { MApp::Get() };

    window.MSurface::imp()->updateBlurMaterial(false); // Committed right after
    window.MSurface::imp()->updateBlurOpacity(false);  // Follows opacity() too

    if (window.MSurface::imp()->backgroundBlur/* && app->wl.svgPathManager*/)
    {
        if (window.vibrancyState() == AKVibrancyState::Enabled && (SkColorGetA(window.m_color) < 255 || window.effectiveOpacity() < 1.f))
        {
            std::vector<MVibrancyView*> vibrancyViews;
            vibrancyViews.reserve(10);
            FindNodesWithType(&window, &vibrancyViews);

            wl_region *region = wl_compositor_create_region(app->wl.compositor);

            for (MVibrancyView *view : vibrancyViews)
            {
                // Hidden or fully transparent views don't request blur.
                if (!view->visible() || view->effectiveOpacity() <= 0.f)
                    continue;

                wl_region_add(region, view->worldRect().x(), view->worldRect().y(), view->worldRect().width(), view->worldRect().height());
            }

            lvr_background_blur_set_region(window.MSurface::imp()->backgroundBlur, region);
            wl_region_destroy(region);

            auto &imp { *window.MSurface::imp() };
            const CZBorderRadius &br { window.borderRadius() };
            int x = window.layout().calculatedMargin(YGEdgeLeft);
            int y = window.layout().calculatedMargin(YGEdgeTop);
            int w = window.layout().calculatedWidth();
            int h = window.layout().calculatedHeight();

            if (imp.blurMaskPath && app->maskingCapabilities().has(MApp::SVGPathCap) && app->wl.svgPathManager)
            {
                // The path is central-node-local, the mask surface-local.
                SkPath path;
                imp.blurMaskPath->offset(x, y, &path);
                const SkString svg { SkParsePath::ToSVGString(path) };

                if (imp.sentBlurMaskSVG != svg.c_str())
                {
                    imp.sentBlurMaskSVG = svg.c_str();
                    auto *svgPath { lvr_svg_path_manager_get_svg_path(app->wl.svgPathManager) };

                    // Keep each request well below the Wayland message size limit.
                    constexpr size_t chunk { 1024 };
                    for (size_t i = 0; i < imp.sentBlurMaskSVG.size(); i += chunk)
                        lvr_svg_path_concat_commands(svgPath, imp.sentBlurMaskSVG.substr(i, chunk).c_str());

                    lvr_svg_path_done(svgPath);
                    lvr_background_blur_set_svg_path_mask(imp.backgroundBlur, svgPath);
                    lvr_svg_path_destroy(svgPath); // The mask has copy semantics
                }
            }
            else if (app->maskingCapabilities().has(MApp::RoundRectCap)) // Unsupported masks are a protocol error
            {
                imp.sentBlurMaskSVG.clear();
                lvr_background_blur_set_round_rect_mask(imp.backgroundBlur,
                                                        x, y, w, h,
                                                        br.fTL, br.fTR, br.fBR, br.fBL);
            }
        }
        else
        {
            wl_region *empty = wl_compositor_create_region(app->wl.compositor);
            lvr_background_blur_set_region(window.MSurface::imp()->backgroundBlur, empty);
            wl_region_destroy(empty);
        }
    }
}

std::optional<RSwapchainImage> MSurface::AcquireImage(MSurface &window) noexcept
{
    auto image { window.imp()->swapchain->acquire() };

    // No free buffer (e.g. a Vulkan acquire timeout), or the connection was lost and the app is about to exit
    if (!image)
    {
        window.target()->markDirty();

        CZTimer::OneShot(16, [w = CZWeak<MSurface>(&window)](CZTimer*){
            if (!w)
                return;

            w->imp()->flags.add(Imp::ForceUpdate);
            w->update();
        });
    }

    return image;
}

void MSurface::PrepareTarget(MSurface &window, const RSwapchainImage &ssImage, SkRegion *outDamage, SkRegion *outOpaque, SkRegion *outInvisible, bool forceFullDamage) noexcept
{
    auto surface { RSurface::WrapImage(ssImage.image) };
    RSurfaceGeometry geo {};
    geo.dst.setWH(
        window.surfaceSize().width() * window.scale(),
        window.surfaceSize().height() * window.scale());
    geo.viewport.setWH(
        window.surfaceSize().width(),
        window.surfaceSize().height());
    surface->setGeometry(geo);
    window.target()->surface = surface;
    window.target()->layoutOnRender = false;
    window.target()->age = forceFullDamage ? 0 : ssImage.age;
    window.target()->outDamage = outDamage;
    window.target()->setBakedNodesScale(window.scale());

    if (true || window.opacity() == 1.f)
        window.target()->outOpaque = outOpaque;
    else
        window.target()->outOpaque = nullptr;

    if (window.wlInvisibleRegion())
        window.target()->outInvisible = outInvisible;
    else
        window.target()->outInvisible = nullptr;
}

void MSurface::setCustomInputRegion(const SkRegion *region) noexcept
{
    if (!region && !imp()->customInputRegion)
        return;

    if (region && imp()->customInputRegion && *region == *imp()->customInputRegion)
        return;

    if (region)
        imp()->customInputRegion = *region;
    else
        imp()->customInputRegion.reset();

    update();
}

void MSurface::setBlurMaskPath(const SkPath *path) noexcept
{
    if (!path && !imp()->blurMaskPath)
        return;

    if (path && imp()->blurMaskPath && *path == *imp()->blurMaskPath)
        return;

    if (path)
        imp()->blurMaskPath = *path;
    else
        imp()->blurMaskPath.reset();

    update();
}

const SkPath *MSurface::blurMaskPath() const noexcept
{
    return imp()->blurMaskPath ? &*imp()->blurMaskPath : nullptr;
}

const SkRegion *MSurface::customInputRegion() const noexcept
{
    return imp()->customInputRegion ? &*imp()->customInputRegion : nullptr;
}

void MSurface::AttachInputRegion(MSurface &window) noexcept
{
    if (const auto &custom { window.imp()->customInputRegion })
    {
        auto *region { wl_compositor_create_region(MApp::Get()->wl.compositor) };

        for (SkRegion::Iterator it(*custom); !it.done(); it.next())
            wl_region_add(region, it.rect().x(), it.rect().y(), it.rect().width(), it.rect().height());

        wl_surface_set_input_region(window.wlSurface(), region);
        wl_region_destroy(region);
        return;
    }

    // This input region is set to prevent decorations to be considered
    // part of the window when clicked by the compositor.
    // An outset of 6 is added for toplevel resize zones
    auto rect { window.worldRect().makeOutset(6, 6) };
    auto *region { wl_compositor_create_region(MApp::Get()->wl.compositor) };
    wl_region_add(region, rect.x(), rect.y(), rect.width(), rect.height());
    wl_surface_set_input_region(window.wlSurface(), region);
    wl_region_destroy(region);
}

void MSurface::AttachOpaqueRegion(MSurface &window, SkRegion &outOpaque) noexcept
{
    // Rounded corners aren't opaque: carve each visible corner mask out of the opaque region.
    for (int i = 0; i < 4; i++)
        if (window.imp()->cornerRadius[i].visible())
            outOpaque.op(window.imp()->cornerRadius[i].worldRect(), SkRegion::Op::kDifference_Op);

    // Decorations may carve additional non-opaque areas.
    if (window.decorationsActive())
        window.decorations()->subtractOpaque(outOpaque);

    wl_region *wlOpaqueRegion = wl_compositor_create_region(MApp::Get()->wl.compositor);
    SkRegion::Iterator opaqueIt { outOpaque };
    while (!opaqueIt.done())
    {
        wl_region_add(wlOpaqueRegion, opaqueIt.rect().x(), opaqueIt.rect().y(), opaqueIt.rect().width(), opaqueIt.rect().height());
        opaqueIt.next();
    }
    wl_surface_set_opaque_region(window.wlSurface(), wlOpaqueRegion);
    wl_region_destroy(wlOpaqueRegion);
}

void MSurface::AttachInvisibleRegion(MSurface &window, SkRegion &outInvisible) noexcept
{
    if (window.wlInvisibleRegion())
    {
        wl_region *wlRegion = wl_compositor_create_region(MApp::Get()->wl.compositor);
        SkRegion::Iterator invisibleIt { outInvisible };
        while (!invisibleIt.done())
        {
            wl_region_add(wlRegion,
                          invisibleIt.rect().x(), invisibleIt.rect().y(),
                          invisibleIt.rect().width(), invisibleIt.rect().height());
            invisibleIt.next();
        }
        lvr_invisible_region_set_region(window.wlInvisibleRegion(), wlRegion);
        wl_region_destroy(wlRegion);
    }
}

void MSurface::PresentImage(MSurface &window, const RSwapchainImage &ssImage, SkRegion &outDamage) noexcept
{
    CZRegionUtils::Scale(outDamage, window.scale());
    window.MSurface::imp()->createCallback();
    wl_surface_set_buffer_scale(window.wlSurface(), window.scale());

    if (window.wlViewport())
        wp_viewport_set_source(window.wlViewport(),
                               wl_fixed_from_int(0),
                               wl_fixed_from_int(0),
                               wl_fixed_from_int(window.surfaceSize().width()),
                               wl_fixed_from_int(window.surfaceSize().height()));

    assert(ssImage.image->size().width() >= window.surfaceSize().width() * window.scale());
    assert(ssImage.image->size().height() >= window.surfaceSize().height() * window.scale());

    window.MSurface::imp()->swapchain->present(ssImage, &outDamage);

    if (!window.MSurface::imp()->flags.has(MSurface::Imp::HasBufferAttached))
    {
        window.onWillMap.notify();
        window.MSurface::imp()->flags.add(MSurface::Imp::HasBufferAttached);
    }
}

SkIRect MSurface::decorationMargins() const noexcept
{
    return imp()->decorationMargins;
}

void MSurface::syncDecorationsMargins() noexcept
{
    SkIRect m { 0, 0, 0, 0 };

    if (decorationsActive())
    {
        imp()->decorations->setVisible(true);
        m = imp()->decorations->margins();
    }
    else if (imp()->decorations)
        imp()->decorations->setVisible(false);

    layout().setPosition(YGEdgeLeft, 0.f);
    layout().setPosition(YGEdgeTop, 0.f);
    layout().setMargin(YGEdgeLeft, m.fLeft);
    layout().setMargin(YGEdgeTop, m.fTop);
    layout().setMargin(YGEdgeRight, m.fRight);
    layout().setMargin(YGEdgeBottom, m.fBottom);

    // Subsurfaces placed relative to the content move with it (sent now: applied in the same
    // commit that shows the content moved, see MSubsurface::CoordinatesOrigin::ParentContent)
    if (m != imp()->decorationMargins)
    {
        imp()->decorationMargins = m;

        for (MSubsurface *subsurface : imp()->subSurfaces)
            subsurface->imp()->syncPos();
    }

    // The content corners moved with the margins; re-anchor the rounded-corner masks.
    updateBorderRadiusMasks();
}

void MSurface::updateBorderRadiusMasks() noexcept
{
    // Decoration margins inset the central node within root; the masks sit at its corners.
    SkIRect m { 0, 0, 0, 0 };
    if (decorationsActive())
        m = imp()->decorations->margins();

    auto app { MApp::Get() };
    const CZBorderRadius &br { imp()->borderRadius };
    const Int32 radii[4] { br.fTL, br.fTR, br.fBR, br.fBL };

    for (int i = 0; i < 4; i++)
    {
        auto &node { imp()->cornerRadius[i] };
        const Int32 r { std::max(0, radii[i]) };

        if (r == 0)
        {
            node.setVisible(false);
            continue;
        }

        node.setVisible(true);
        node.setImage(app->theme()->csdBorderRadiusMask(scale(), r));
        node.layout().setWidth(r);
        node.layout().setHeight(r);
    }

    // Edge-anchored so the corners follow the content when the surface resizes.
    imp()->cornerRadius[0].layout().setPosition(YGEdgeLeft,   m.fLeft);   // TL
    imp()->cornerRadius[0].layout().setPosition(YGEdgeTop,    m.fTop);
    imp()->cornerRadius[1].layout().setPosition(YGEdgeRight,  m.fRight);  // TR
    imp()->cornerRadius[1].layout().setPosition(YGEdgeTop,    m.fTop);
    imp()->cornerRadius[2].layout().setPosition(YGEdgeRight,  m.fRight);  // BR
    imp()->cornerRadius[2].layout().setPosition(YGEdgeBottom, m.fBottom);
    imp()->cornerRadius[3].layout().setPosition(YGEdgeLeft,   m.fLeft);   // BL
    imp()->cornerRadius[3].layout().setPosition(YGEdgeBottom, m.fBottom);
}

MSurface::Imp *MSurface::imp() const noexcept
{
    return m_imp.get();
}
