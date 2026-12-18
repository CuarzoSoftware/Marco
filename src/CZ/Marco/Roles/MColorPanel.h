#ifndef CZ_MCOLORPANEL_H
#define CZ_MCOLORPANEL_H

#include <CZ/Marco/Roles/MPanelWindow.h>
#include <CZ/Marco/Nodes/MPopUpButton.h>
#include <CZ/AK/Nodes/AKNumberField.h>
#include <CZ/AK/Nodes/AKSegmentedControl.h>
#include <CZ/AK/Nodes/AKTextInput.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/skia/core/SkColor.h>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

/**
 * @brief The Colors window: where any color is chosen (like macOS's color panel).
 *
 * One for the whole app (Get()), shown by whoever wants a color (show()): its changes go to that
 * one (the target) until another one shows it. Usually through an MColorWell, or a "Show Colors…"
 * item next to a few swatches.
 *
 * - Color Wheel: hue and saturation in a wheel, the brightness below.
 * - Color Sliders: gray scale, RGB (and its hex code) or HSB, each with its number.
 * - Opacity (unless the target doesn't want it, see show()).
 * - Saved colors, at the bottom: shared by all apps (`$XDG_CONFIG_HOME/cuarzo/colors`). A click on
 *   an empty one keeps the current color there, on another one chooses it (right click: remove it).
 */
class CZ::MColorPanel final : public MPanelWindow
{
public:
    /// The app's (made when first asked for).
    static MColorPanel &Get() noexcept;

    /// Called with the color while it's being chosen (several times per drag).
    using Changed = std::function<void(const SkColor4f &color)>;

    /**
     * @brief Shows it with @p color for @p owner: the colors chosen go to @p changed from now on,
     *        until another one shows it, it's released (release()) or @p owner is destroyed.
     *
     * @param showsAlpha Whether the opacity can be chosen (if not, colors are always opaque).
     * @param parent The window it's for, if any: it stays above it.
     */
    void show(CZObject *owner, const SkColor4f &color, Changed changed, bool showsAlpha = true, MToplevel *parent = nullptr) noexcept;

    /// The window @p node is in (the toplevel of a popup's): the one to pass to show().
    static MToplevel *WindowOf(const AKNode &node) noexcept;

    /// Colors chosen go to no one anymore, if they went to @p owner (it stays shown).
    void release(CZObject *owner) noexcept;

    /// Whether colors chosen go to @p owner.
    bool targets(const CZObject *owner) const noexcept { return owner && m_owner.get() == owner && m_changed; }

    /// Changes the color shown, without telling the target (e.g. its object changed by other means).
    void setColor(const SkColor4f &color) noexcept;
    SkColor4f color() const noexcept;

    void setShowsAlpha(bool showsAlpha) noexcept;
    bool showsAlpha() const noexcept { return m_showsAlpha; }

    /// The color being chosen, as it changes (whoever the target is).
    CZSignal<const SkColor4f&> onColorChanged;

    /// @cond INTERNAL
    class Bar;
    class Wheel;
    class Well;
    class Saved;
    ~MColorPanel() noexcept;
    /// @endcond

private:
    enum class Mode { Wheel, Sliders };
    MColorPanel() noexcept;

    // Chosen by the user: shown, then told
    void choose(float h, float s, float v, float a) noexcept;
    void chooseRGB(const SkColor4f &color) noexcept;
    void setMode(Mode mode) noexcept;
    void setSliders(size_t kind) noexcept;
    void updateControls() noexcept;
    void loadSaved() noexcept;
    void storeSaved() noexcept;

    // HSB (the hue is kept while there's no saturation or brightness), opacity
    float m_h { 0.f }, m_s { 0.f }, m_v { 0.f }, m_a { 1.f };
    bool m_showsAlpha { true };
    bool m_updating { false };
    Mode m_mode { Mode::Wheel };
    size_t m_sliders { 1 };

    CZWeak<CZObject> m_owner;
    Changed m_changed;

    AKSegmentedControl m_modes { {}, this };
    AKContainer m_wellRow { YGFlexDirectionRow, false, this };
    std::unique_ptr<Well> m_well;

    // Color Wheel
    AKContainer m_wheelView { YGFlexDirectionColumn, false, this };
    std::unique_ptr<Wheel> m_wheel;
    std::unique_ptr<Bar> m_brightness;

    // Color Sliders
    AKContainer m_slidersView { YGFlexDirectionColumn, false, this };
    MPopUpButton m_slidersKind { { "Gray Scale Slider", "RGB Sliders", "HSB Sliders" }, &m_slidersView };
    struct Channel
    {
        std::unique_ptr<AKContainer> row;
        std::unique_ptr<AKText> name;
        std::unique_ptr<Bar> bar;
        std::unique_ptr<AKNumberField> number;
    };
    std::array<Channel, 3> m_channels;
    AKContainer m_hexRow { YGFlexDirectionRow, false, &m_slidersView };
    AKText m_hexName { "Hex Color #", &m_hexRow };
    AKTextInput m_hex { "", &m_hexRow };

    // Opacity
    AKContainer m_alphaRow { YGFlexDirectionRow, false, this };
    AKText m_alphaName { "Opacity", &m_alphaRow };
    std::unique_ptr<Bar> m_alpha;
    AKNumberField m_alphaNumber { 0., 100., 0, &m_alphaRow };

    // Saved colors
    AKContainer m_savedRow { YGFlexDirectionRow, false, this };
    std::vector<std::unique_ptr<Saved>> m_saved;
};

#endif // CZ_MCOLORPANEL_H
