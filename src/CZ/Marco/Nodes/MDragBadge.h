#ifndef CZ_MDRAGBADGE_H
#define CZ_MDRAGBADGE_H

#include <CZ/Marco/Marco.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <string>

/**
 * @brief What's being dragged inside of a window ("3 messages"), in a small capsule beside the
 *        pointer. Hidden until show().
 *
 * It's only for drags which stay in the window, e.g. from a list to the sidebar. The ones to other
 * windows have an icon of their own (see MDNDManager).
 *
 * @code
 * MDragBadge badge { this };
 * list.onDrag = [&](SkPoint pos){ if (!badge.visible()) badge.show("3 messages"); badge.moveTo(pos); };
 * list.onDragEnd = [&](bool){ badge.setVisible(false); };
 * @endcode
 */
class CZ::MDragBadge : public AKRoundSolidColor
{
public:
    /** @brief Creates a hidden badge, added to @p parent: the window, so it's above its content. */
    MDragBadge(AKNode *parent = nullptr) noexcept;

    /** @brief Shows it with @p text. */
    void show(const std::string &text) noexcept;

    /** @brief Places it beside the pointer, at @p pos (in scene coordinates, as the pointer events have it). */
    void moveTo(SkPoint pos) noexcept;

    AKText text; ///< What it says
};

#endif // CZ_MDRAGBADGE_H
