#include <CZ/Marco/Private/MPointerInput.h>
#include <CZ/Marco/Private/MHelpTagPrivate.h>
#include <CZ/Marco/Private/MPopupPrivate.h>
#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/AK/AKApp.h>
#include <CZ/Core/CZCore.h>

using namespace CZ;

// The mouse while a tablet tool or a finger is the pointer: Kay ignores it (see AKTablet and AKTouch)
static bool Ignored(const CZInputEvent &event) noexcept
{
    return event.isPointerEvent() && (AKApp::Get()->tablet().focus() || AKApp::Get()->touch().hasPointer());
}

void MPointerInput::Entered(const CZInputEvent &event, MSurface &surface) noexcept
{
    CZCore::Get()->sendEvent(event, surface.scene());
}

void MPointerInput::Moved(const CZInputEvent &event) noexcept
{
    CZCore::Get()->sendEvent(event, *AKApp::Get());

    if (!Ignored(event))
        MHelpTagInput::PointerMoved(); // After the scene found what's under it
}

void MPointerInput::Button(const CZInputEvent &event, bool pressed) noexcept
{
    pressed = pressed && !Ignored(event);

    if (pressed)
        MPopup::Imp::Pressed();

    CZCore::Get()->sendEvent(event, *AKApp::Get());

    if (pressed)
        MHelpTagInput::Pressed();
}

void MPointerInput::Left(const CZInputEvent &event) noexcept
{
    const bool ignored { Ignored(event) };
    CZCore::Get()->sendEvent(event, *AKApp::Get());

    if (!ignored)
        MHelpTagInput::Left();
}
