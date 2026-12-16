#ifndef CZ_MMENUSHORTCUT_H
#define CZ_MMENUSHORTCUT_H

#include <CZ/Marco/Marco.h>
#include <CZ/AK/Nodes/AKBakeable.h>
#include <CZ/Core/CZAdaptive.h>
#include <CZ/Heaven/HNShortcut.h>
#include <CZ/skia/core/SkFont.h>
#include <string>
#include <vector>

/**
 * @brief The shortcut at the end of a menu's row, e.g. "⌃⇧S": the modifiers' symbols in macOS order
 *        (⌃ Ctrl, ⌥ Alt, ⇧ Shift, ⌘ Super) followed by the key (HNShortcut::keyLabel()).
 *
 * Drawn symbol by symbol, instead of with an AKText, so each one can have its own font and size: the
 * key is in Inter, like the row's text, the symbols come from a font that draws them well, a bit larger
 * than the text (they're thin), and they're all centered on the key's capital letters.
 *
 * Each symbol is centered in a cell of the same width, and a menu gives all its shortcuts the width of
 * its widest one (see setColumnWidth()): they line up symbol by symbol.
 */
class CZ::MMenuShortcut final : public AKBakeable
{
public:
    /** @brief Changes tracked in addition to AKBakeable::Changes. */
    enum Changes
    {
        CHGlyphs = AKBakeable::CHLast, ///< The shortcut, its color or its size changed.
        CHLast                         ///< Marker for subclass chaining.
    };

    MMenuShortcut(AKNode *parent = nullptr) noexcept;

    void setShortcut(const HNShortcut &shortcut) noexcept;
    const HNShortcut &shortcut() const noexcept { return m_shortcut; }

    void setTextColor(CZAdaptiveColor color) noexcept;

    /** @brief The size of the key (the symbols are a bit larger). */
    void setFontSize(SkScalar size) noexcept;

    /** @brief The width its symbols need. */
    SkScalar naturalWidth() const noexcept { return m_naturalWidth; }

    /** @brief Its width: @p width, or naturalWidth() if it's wider. It's drawn from the left. */
    void setColumnWidth(SkScalar width) noexcept;

protected:
    void bakeEvent(const AKBakeEvent &event) override;

private:
    /// @cond INTERNAL
    struct Part
    {
        std::string text;
        SkFont font;
        float width;
    };

    void relayout() noexcept;
    float height() const noexcept { return m_fontSize * 4.f / 3.f; }
    HNShortcut m_shortcut;
    std::vector<Part> m_parts;
    CZAdaptiveColor m_textColor { 0xFF000000 };
    SkColor m_resolved { 0xFF000000 };
    float m_fontSize { 12.f }, m_naturalWidth { 0.f }, m_columnWidth { 0.f };
    /// @endcond
};

#endif // CZ_MMENUSHORTCUT_H
