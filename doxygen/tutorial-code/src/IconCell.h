#pragma once

#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKRoundSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/Core/CZDoubleClick.h>
#include <CZ/Core/CZSignal.h>
#include <CZ/Core/Events/CZPointerButtonEvent.h>
#include <optional>

using namespace CZ;

// An icon of the grid, with its name below
class IconCell : public AKContainer
{
public:
    IconCell();
    void show(const std::string &theme, const std::string &icon, size_t index, bool selected, float size);

    CZSignal<size_t, const CZPointerButtonEvent&> onPressed;
    CZSignal<> onDoubleClicked;
    CZSignal<size_t, const CZInputEvent&> onDragged; // With the press that started it

protected:
    void pointerButtonEvent(const CZPointerButtonEvent &event) override;
    void pointerMoveEvent(const CZPointerMoveEvent &event) override;

private:
    size_t m_index { 0 };
    std::optional<CZPointerButtonEvent> m_press; // While the button is held
    SkPoint m_pressPos;
    CZDoubleClick m_doubleClick;
    AKRoundSolidColor m_highlight;
    AKImageFrame m_image { this };
    AKText m_name { "", this };
};
