#ifndef MMENUDIVIDER_H
#define MMENUDIVIDER_H

#include <CZ/Marco/Nodes/MMenuItem.h>
#include <CZ/AK/Nodes/AKSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <memory>
#include <string>

/**
 * @brief A horizontal separator between menu rows, optionally with the title of the ones below.
 *        Not selectable.
 *
 * Its view hides the ones with nothing to separate. Those with a title stay, without the line at the
 * top and bottom of the menu.
 */
class CZ::MMenuDivider : public MMenuItem
{
public:
    /** @brief Creates a divider, added to @p parent (usually an MMenuView). */
    MMenuDivider(AKNode *parent = nullptr) noexcept;

    bool enabled() const noexcept override { return false; }

    /** @brief The title below the line (empty: none, the default). */
    void setTitle(const std::string &title) noexcept;

    void applyStyle(const MMenuStyle &style) noexcept override;

    AKSolidColor line; ///< The 1px line.
    std::unique_ptr<AKText> title; ///< nullptr if it has none, see setTitle()
};

#endif // MMENUDIVIDER_H
