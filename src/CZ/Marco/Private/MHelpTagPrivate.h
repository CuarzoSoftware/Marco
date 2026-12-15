#ifndef MHELPTAGPRIVATE_H
#define MHELPTAGPRIVATE_H

// Input seen by Marco (see MWlPointer, MWlKeyboard): the help tags set with MHelpTag::Set() follow it
namespace CZ::MHelpTagInput
{
    void PointerMoved() noexcept;
    void Pressed() noexcept;   // A button or a key: hidden until the pointer moves
    void Left() noexcept;      // The pointer left the window
}

#endif // MHELPTAGPRIVATE_H
