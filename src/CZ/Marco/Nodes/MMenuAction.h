#ifndef MMENUACTION_H
#define MMENUACTION_H

#include <CZ/Marco/Nodes/MMenuItem.h>
#include <CZ/Marco/Nodes/MMenuShortcut.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKPath.h>
#include <CZ/AK/Nodes/AKFontIcon.h>
#include <memory>

/**
 * @brief A clickable menu row: optional check mark, optional icon, title and optional shortcut.
 */
class CZ::MMenuAction : public MMenuItem
{
public:
    /** @brief Creates an action with the given title, added to @p parent (usually an MMenuView). */
    MMenuAction(const std::string &text = "", AKNode *parent = nullptr) noexcept;

    /** @brief Sets the title. */
    void setText(const std::string &text) noexcept;

    /**
     * @brief Sets the icon shown before the title (`nullptr` removes it).
     *
     * @param tinted Drawn in the color of the title (a symbol), instead of with its own colors.
     */
    void setIcon(std::shared_ptr<RImage> icon, bool tinted = false) noexcept;

    /** @brief The icon, from images made for the size it's drawn at (see AKImageFrame::setImageProvider()). */
    void setIconProvider(AKImageFrame::ImageProvider provider, bool tinted = false) noexcept;

    /** @brief Like setIconProvider(), without waiting for the images (see AKImageFrame::setAsyncImageProvider()). */
    void setAsyncIconProvider(AKImageFrame::AsyncImageProvider provider, bool tinted = false) noexcept;

    /** @brief Sets the shortcut shown at the end, e.g. "⌃C" or "Ctrl+C" (empty removes it). Display only. */
    void setShortcut(const HNShortcut &shortcut) noexcept;

    /** @brief Enables or disables the action (disabled actions are dimmed and can't be activated). */
    void setEnabled(bool enabled) noexcept;
    bool enabled() const noexcept override { return m_enabled; }

    /// Shows a check mark in the leading gutter (see MMenuView::setCheckGutter()).
    void setChecked(bool checked) noexcept;

    /** @brief Whether the check mark is shown, see setChecked(). */
    bool checked() const noexcept { return m_checked; }

    /**
     * @brief Makes it open @p menu while hovered, at its right (see MMenu::addMenu()), with a
     *        chevron at its end instead of a shortcut. `nullptr` removes it.
     */
    void setSubmenu(MMenu *menu) noexcept;
    MMenu *submenu() const noexcept override { return m_submenu; }

    void setHover(bool hover) noexcept override;
    void setCheckGutterVisible(bool visible) noexcept override;
    void applyStyle(const MMenuStyle &style) noexcept override;

    AKPath check;                       ///< The check mark.
    std::unique_ptr<AKImageFrame> icon; ///< The icon, `nullptr` if not set (see setIcon()).
    AKText text;                        ///< The title.
    AKContainer spacer;                 ///< Flexible space between the title and the shortcut.
    std::unique_ptr<MMenuShortcut> shortcut; ///< The shortcut, `nullptr` if not set (see setShortcut()).
    std::unique_ptr<AKFontIcon> chevron; ///< Shown if it opens a submenu (see setSubmenu()).

protected:
    /** @brief Shows the chevron of a row which opens a submenu (setSubmenu() does it). */
    void showChevron(bool shown) noexcept;

private:
    void applyColors() noexcept;
    void makeIcon(bool tinted) noexcept;
    bool m_hover { false };
    bool m_enabled { true };
    bool m_checked { false };
    bool m_gutter { false };
    bool m_iconTinted { false };
    MMenu *m_submenu { nullptr };
};

#endif // MMENUACTION_H
