#ifndef CZ_MTEXTINPUT_H
#define CZ_MTEXTINPUT_H

#include <CZ/Core/Cuarzo.h>

struct wl_registry;

namespace CZ
{
/**
 * @brief Input methods (text-input-unstable-v3), e.g. to write in Japanese or the compositor's on-screen keyboard.
 *
 * All text fields and web pages (see AKTextInputClient) work with them: the compositor is told about the one being edited,
 * and what the input method writes goes there (AKTextInputClient::applyInput()). Apps don't have to do anything.
 */
namespace MTextInput
{
    /// From the registry: binds the global if @p interface is it (returns true then).
    bool Bind(wl_registry *registry, UInt32 name, const char *interface, UInt32 version) noexcept;

    /// The seat was bound.
    void SeatBound() noexcept;

    /// Tells the compositor what changed in the field being edited, if there's one. Once the surfaces are updated.
    void Sync() noexcept;
}
}

#endif // CZ_MTEXTINPUT_H
