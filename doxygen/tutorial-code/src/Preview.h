#pragma once

#include <CZ/Marco/Roles/MPanelWindow.h>
#include <CZ/AK/Nodes/AKCanvas.h>
#include <CZ/AK/Nodes/AKImageFrame.h>

using namespace CZ;

// Squares of two grays, like image editors show what's transparent
class Checkerboard : public AKCanvas
{
public:
    using AKCanvas::AKCanvas;

protected:
    void draw(SkCanvas &canvas, const SkSize &size) override;
};

// A window with a big picture of an icon
class Preview : public MPanelWindow
{
public:
    Preview();
    void show(const std::string &theme, const std::string &icon);

private:
    Checkerboard m_board { this };
    AKImageFrame m_image { &m_board };
};
