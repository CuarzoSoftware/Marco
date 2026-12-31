#pragma once

#include "Themes.h"
#include "Preview.h"
#include <CZ/Marco/MCommands.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Roles/MDND.h>
#include <CZ/Marco/Nodes/MSidebar.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKGridView.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKSearchField.h>
#include <CZ/AK/Nodes/AKSidebarList.h>
#include <CZ/AK/Nodes/AKSolidColor.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Effects/AKEdgeShadow.h>
#include <CZ/AK/AKTheme.h>
#include <optional>

using namespace CZ;

class Window : public MToplevel
{
public:
    Window();

protected:
    void keyboardKeyEvent(const CZKeyboardKeyEvent &event) override;

private:
    void showTheme(const std::string &id);
    void filter();
    void select(std::optional<size_t> index);
    void startDrag(size_t index, const CZInputEvent &press);
    void addCommands();
    void setIconSize(float size);

    Themes m_themes;
    std::string m_theme;              // The one shown
    std::vector<std::string> m_icons; // Its icons
    std::vector<std::string> m_shown; // Those matching the search
    std::optional<size_t> m_selected; // Of m_shown
    float m_iconSize { 48.f };

    MSidebar m_sidebar { this };
    AKSidebarList m_list { &m_sidebar.content };

    AKSolidColor m_content { AKTheme::WindowBackground, this };
    AKContainer m_header { YGFlexDirectionRow, false, &m_content };
    AKContainer m_titles { YGFlexDirectionColumn, false, &m_header };
    AKText m_title { "Icon Browser", &m_titles };
    AKText m_subtitle { "Choose a theme", &m_titles };
    AKEdgeShadow m_sidebarShadow { CZEdgeLeft, &m_content };
    AKSearchField m_search { "Search", &m_header };
    AKGridView m_grid { &m_content };
    AKEdgeShadow m_headerShadow { CZEdgeBottom, &m_content };

    // What's being dragged
    MDND m_drag;
    AKImageFrame m_dragImage { &m_drag };
    std::string m_dragUri;

    Preview m_preview;

    MCommands m_commands { this };
};
