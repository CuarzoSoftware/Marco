#ifndef MSUBSURFACE_H
#define MSUBSURFACE_H

#include <CZ/Marco/Roles/MSurface.h>

/**
 * @brief Represents a subwindow.
 *
 * This class implements the `wl_subsurface` role as specified by the Wayland protocol.
 *
 * A subsurface must have a mapped parent surface in order to be mapped and can be positioned
 * relative to its top-left corner, see setParent() and setPos().
 *
 * They can be children of any type of surface role, see MSurface::subsurfaces().
 *
 * Its position is relative to the parent surface's top-left corner by default. A parent with
 * decorations (e.g. a toplevel's shadow, see MSurface::setDecorations()) draws its content inset
 * by their margins, which may change at any time (e.g. the shadow shrinks when the window is
 * deactivated): with CoordinatesOrigin::ParentContent the position is relative to the content
 * instead, and the subsurface follows it by itself (see setCoordinatesOrigin()).
 */
class CZ::MSubsurface : public MSurface
{
public:
    /// What the position (see setPos()) is relative to.
    enum class CoordinatesOrigin
    {
        /// The parent surface's top-left corner (the default, like `wl_subsurface`).
        ParentSurface,

        /// The top-left corner of the parent's content, inside its decoration margins (see
        /// MSurface::decorationMargins()). The subsurface moves with the content when they change.
        ParentContent
    };

    /**
     * @brief Constructs a subsurface.
     *
     * @param parent The parent surface. If `nullptr`, the subsurface will not be mapped.
     */
    MSubsurface(MSurface *parent = nullptr) noexcept;

    /**
     * @brief Destroys the subsurface.
     */
    ~MSubsurface();

    /**
     * @brief Gets the current parent surface.
     *
     * @return A pointer to the parent surface, or `nullptr` if no parent is set.
     */
    MSurface *parent() const noexcept;

    /**
     * @brief Sets the parent surface.
     *
     * Assigns a new parent surface to the subsurface. The parent surface must not
     * be a descendant of the current subsurface, otherwise, this operation is ignored.
     * The subsurface is added to the end of the parent's subsurface list, ensuring it
     * is on top of all its siblings.
     *
     * Setting the parent to `nullptr` unmaps the subsurface and clears the parent relationship.
     *
     * @param surface The new parent surface, or `nullptr` to unset the parent.
     * @return `true` if the operation was successful, `false` otherwise.
     *
     * @see placeAbove()
     * @see placeBelow()
     */
    bool setParent(MSurface *surface) noexcept;

    /**
     * @brief Gets the iterator linking to the parent's subsurface list.
     *
     * The returned iterator is valid only if a parent is currently assigned to this sub-surface.
     *
     * @see MSurface::subsurfaces()
     *
     * @return An iterator referencing the parent's list of subsurfaces.
     */
    const std::list<MSubsurface*>::iterator &parentLink() const noexcept;

    /**
     * @brief Places this subsurface above another sibling subsurface.
     *
     * The specified sibling subsurface must belong to the same parent, see setParent().
     * If `nullptr` is passed, this subsurface will be placed directly above the current parent().
     *
     * @param subSurface The sibling subsurface to place this subsurface above, or nullptr.
     * @return `true` if the operation was successful, `false` otherwise.
     */
    bool placeAbove(MSubsurface *subSurface) noexcept;

    /**
     * @brief Places this subsurface below another sibling subsurface.
     *
     * The specified sibling subsurface must belong to the same parent, see setParent().
     * If `nullptr` is passed, this subsurface will be placed directly below the current parent()
     * (the parent is drawn over it).
     *
     * @param subSurface The sibling subsurface to place this subsurface below, or nullptr.
     * @return `true` if the operation was successful, `false` otherwise.
     */
    bool placeBelow(MSubsurface *subSurface) noexcept;

    /**
     * @brief Sets the position of the subsurface.
     *
     * The position is relative to the top-left corner of the parent surface, or of its content
     * (see setCoordinatesOrigin()).
     *
     * @param pos The new position as an SkIPoint.
     */
    void setPos(const SkIPoint &pos) noexcept;

    /**
     * @brief Sets the position of the subsurface.
     *
     * Overload for specifying the position using individual X and Y coordinates.
     *
     * @param x The X-coordinate of the new position.
     * @param y The Y-coordinate of the new position.
     */
    void setPos(Int32 x, Int32 y) noexcept { setPos({x, y}); };

    /**
     * @brief Sets what the position is relative to (CoordinatesOrigin::ParentSurface by default).
     *
     * With CoordinatesOrigin::ParentContent the position sent to the compositor is pos() plus the
     * parent's decoration margins (left, top), updated whenever they change, in the same parent
     * commit that moves the content. pos() stays the position given to setPos().
     */
    void setCoordinatesOrigin(CoordinatesOrigin origin) noexcept;

    /// What the position is relative to, see setCoordinatesOrigin().
    CoordinatesOrigin coordinatesOrigin() const noexcept;

    /**
     * @brief Gets the current position of the subsurface.
     *
     * The position given to setPos(), relative to coordinatesOrigin() (the parent surface's
     * top-left corner by default).
     *
     * @see setPos()
     *
     * @return The current position as an SkIPoint.
     */
    const SkIPoint &pos() const noexcept;

    /**
     * @brief Whether the parent surface, or one of its ancestors, has the given role.
     *
     * Walks up from parent() through the parents of popups (MPopup::parent()) and of toplevels
     * (MToplevel::parentToplevel()).
     */
    bool isChildOfRole(Role role) const noexcept;

    /// @cond INTERNAL
    class Imp;
    Imp *imp() const noexcept;
    /// @endcond
private:
    std::unique_ptr<Imp> m_imp;
protected:
    /// @cond INTERNAL
    void onUpdate() noexcept override;
    void render() noexcept;
    /// @endcond
};

#endif // MSUBSURFACE_H
