#ifndef CZ_MINPUTPOPUP_H
#define CZ_MINPUTPOPUP_H

#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/Core/CZWeak.h>

struct zwp_input_popup_surface_v2;

/**
 * @brief A panel shown by an input method next to the cursor of a text field of another app.
 *
 * It looks like an MPopover, sized by its content. The compositor places it (below the cursor, or above it if it doesn't
 * fit), and only shows it while its MInputMethod is active(). It never gets the keyboard: the input method does, see
 * MInputMethod::grabKeyboard().
 */
class CZ::MInputPopup : public MSurface
{
public:
    /** @brief Creates it (unmapped) for @p method. */
    MInputPopup(MInputMethod &method) noexcept;
    ~MInputPopup() noexcept;

    static constexpr SkScalar Padding { 12.f }; ///< Around content

    /** @brief Its input method, `nullptr` if it's gone. */
    MInputMethod *inputMethod() const noexcept { return m_method; }

private:
    AKContainer m_slot { YGFlexDirectionColumn, false, this };
    MVibrancyView m_vibrancy { this };

public:
    AKContainer &content { m_slot }; ///< The app's controls go here

protected:
    /// @cond INTERNAL
    void onUpdate() noexcept override;
    void render() noexcept;
    /// @endcond

private:
    friend class MInputMethod;
    void unsetRole() noexcept;
    CZWeak<MInputMethod> m_method;
    zwp_input_popup_surface_v2 *m_popup { nullptr };
};

#endif // CZ_MINPUTPOPUP_H
