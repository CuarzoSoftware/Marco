#include "Themes.h"
#include <CZ/XDG/XDGIconTheme.h>
#include <algorithm>
#include <set>

std::vector<Themes::Theme> Themes::list()
{
    std::vector<Theme> list;

    for (const auto &[id, theme] : m_kit->iconThemeManager().themes())
        if (!theme->hidden() && !theme->iconDirectories().empty()) // Without icons: a cursor theme
            list.push_back({ id, std::string(theme->displayName()) });

    std::sort(list.begin(), list.end(), [](const Theme &a, const Theme &b){ return a.name < b.name; });
    return list;
}

std::vector<std::string> Themes::icons(const std::string &id)
{
    // An icon can be in many directories (one per size): the set keeps each name once, sorted
    std::set<std::string> names;
    const auto &themes { m_kit->iconThemeManager().themes() };

    if (const auto it { themes.find(id) }; it != themes.end())
        for (const XDGIconDirectory &dir : it->second->iconDirectories())
            for (const auto &[name, icon] : dir.icons())
                names.emplace(name);

    return { names.begin(), names.end() };
}

std::filesystem::path Themes::file(const std::string &id, const std::string &icon)
{
    // The largest version there is
    const XDGIcon *found { m_kit->iconThemeManager().findIcon(icon, 512, 1, XDGIcon::PNG | XDGIcon::SVG, { id }) };

    if (!found)
        return {};

    // Many icons are links to others: the real file
    std::error_code error;
    return std::filesystem::canonical(found->getPath(found->extensions() & XDGIcon::SVG ? XDGIcon::SVG : XDGIcon::PNG), error);
}

ABIconKey Themes::Key(const std::string &id, const std::string &icon)
{
    ABIconKey key;
    key.names = { icon };
    key.themes = { id };
    return key;
}
