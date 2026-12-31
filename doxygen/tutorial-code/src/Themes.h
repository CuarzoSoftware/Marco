#pragma once

#include <CZ/AssetBroker/ABIconKey.h>
#include <CZ/XDG/XDGKit.h>
#include <filesystem>
#include <string>
#include <vector>

using namespace CZ;

// The icon themes installed in the system
class Themes
{
public:
    struct Theme
    {
        std::string id;   // The name of its folder: "breeze-dark"
        std::string name; // What users see: "Breeze Dark"
    };

    std::vector<Theme> list();
    std::vector<std::string> icons(const std::string &id);

    // What to ask for to draw an icon of a theme
    static ABIconKey Key(const std::string &id, const std::string &icon);
    std::filesystem::path file(const std::string &id, const std::string &icon);

private:
    std::shared_ptr<XDGKit> m_kit { XDGKit::Make() };
};
