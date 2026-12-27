#ifndef MPOINTERINPUT_H
#define MPOINTERINPUT_H

#include <CZ/Marco/Marco.h>

/* Sends Kay the input of the devices that move the cursor (see MWlPointer and MTablet), along with
 * what Marco does for all of them: closing popups and showing help tags. */
namespace CZ::MPointerInput
{
    void Entered(const CZInputEvent &event, MSurface &surface) noexcept;
    void Moved(const CZInputEvent &event) noexcept;
    void Button(const CZInputEvent &event, bool pressed) noexcept; // Also the tip of a pen
    void Left(const CZInputEvent &event) noexcept;
}

#endif // MPOINTERINPUT_H
