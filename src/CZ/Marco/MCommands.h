#ifndef CZ_MCOMMANDS_H
#define CZ_MCOMMANDS_H

#include <CZ/Marco/Marco.h>
#include <CZ/Heaven/HNShortcut.h>
#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZSignal.h>
#include <CZ/Core/CZTimer.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace CZ
{
    class CZKeyboardKeyEvent;
    namespace HNClientAPI { class HNTopbar; class HNObject; class HNAction; class HNToggle; class HNMenu; }
}

/**
 * @brief An app's commands (New, Copy, Show Sidebar…), each with its title, shortcut and action:
 *        they fill the menu bar and the context menus, and run from their shortcuts.
 *
 * Each command has an id ("new-reminder") and, besides its action, can say when it's enabled, when
 * it's checked (a toggle: "Show Sidebar") and what it's called now ("Undo Typing"). Those are asked
 * every time a menu shows them, so nothing has to be kept up to date by hand.
 *
 * @code
 * MCommands commands { window };
 * commands.add("undo", "Undo", "⌃Z", [&]{ doc.undo(); }, [&]{ return doc.canUndo(); }).title = [&]{ return "Undo " + doc.undoName(); };
 * commands.add("sidebar", "Show Sidebar", "⌃⌥S", [&]{ toggleSidebar(); }, {}, [&]{ return sidebarShown(); });
 * commands.setMenuBar({ { "Edit", { "undo", "redo", "-", "copy" } }, { "View", { "sidebar" } } });
 *
 * void Window::keyboardKeyEvent(const CZKeyboardKeyEvent &e)
 * {
 *     MToplevel::keyboardKeyEvent(e);
 *     commands.handleKey(e);
 * }
 * @endcode
 *
 * The menu bar is the desktop's (Heaven, see MApp::heaven()), shown while the window is the active
 * one. Without a bar the shortcuts still work. Shortcuts are written as in macOS menus, with ⌃ for
 * Ctrl (see HNShortcut): "⌃⇧Z", "⌃⌥S", "⌫".
 *
 */
class CZ::MCommands final : public CZObject
{
public:
    /** @brief A command. Only @ref run is needed. */
    struct Command
    {
        std::string title;              ///< In the menus ("Show Sidebar")
        HNShortcut shortcut;            ///< Empty: none
        std::function<void()> run;      ///< What it does
        std::function<bool()> enabled;  ///< Empty: always enabled
        std::function<bool()> checked;  ///< Not empty: a toggle, checked when it returns true
        std::function<std::string()> dynamicTitle; ///< Not empty: the title, asked each time it's shown ("Undo Typing")
        bool radio { false };           ///< Its check is a radio button (one of a set)
    };

    /**
     * @brief A menu of the menu bar ("Edit"): the ids of its commands, in order.
     *
     * "-" is a divider. ">Title" starts a submenu, which takes the ids up to "<". "@name" is a list
     * made each time its menu opens (see addList()), at the end of its menu or submenu. A submenu
     * with only a list is disabled while the list is empty.
     */
    struct Menu
    {
        std::string title;
        std::vector<std::string> items;
        std::function<std::string()> dynamicTitle {}; ///< Not empty: the title, asked on each update()
    };

    /** @brief An item of a list (see addList()). */
    struct Item
    {
        std::string title {};         ///< Empty: a divider
        std::function<void()> run {}; ///< What it does
        bool enabled { true };
        std::optional<bool> checked {}; ///< Set: with a check mark (or room for it)
        std::string icon {};            ///< Its icon's name, shown by the menu bar (not by fill())
    };

    /**
     * @brief Runs the commands listed in an environment variable ("new-card,wait:500,save"), one
     *        after the other: for scripts and tests.
     *
     * Create it before MApp::run(). It does nothing if the variable isn't set. "wait:500" waits that
     * many milliseconds more.
     */
    class Script
    {
    public:
        /**
         * @param variable The environment variable ("MAIL_COMMANDS")
         * @param run      Runs a command, given its id
         * @param startMs  The time until the first one, for the window to be shown
         * @param gapMs    The time between them
         */
        Script(const char *variable, std::function<void(const std::string &id)> run, UInt32 startMs = 1500, UInt32 gapMs = 1000) noexcept;

    private:
        void next() noexcept;
        std::function<void(const std::string &)> m_run;
        std::vector<std::string> m_ids;
        size_t m_next { 0 };
        UInt32 m_gapMs;
        CZTimer m_timer;
    };

    /**
     * @brief Commands of @p window: its menu bar is the bar's while it's the active window, and
     *        the keys typed in its text fields go to them, not to the shortcuts (see handleKey()).
     */
    explicit MCommands(MToplevel *window = nullptr) noexcept;
    ~MCommands() noexcept;

    /** @brief Adds a command (or replaces the one with that id), returned to set more of it. */
    Command &add(const std::string &id, const std::string &title, const HNShortcut &shortcut, std::function<void()> run,
                 std::function<bool()> enabled = {}, std::function<bool()> checked = {}) noexcept;

    /**
     * @brief Adds a list of items which aren't fixed (recent files, windows…), made by @p items
     *        each time a menu with "@name" opens.
     */
    void addList(const std::string &name, std::function<std::vector<Item>()> items) noexcept;

    /** @brief The command @p id, nullptr if there's none. */
    Command *find(const std::string &id) noexcept;

    /** @brief Whether the command @p id exists and is enabled. */
    bool enabled(const std::string &id) const noexcept;

    /** @brief Whether the command @p id is a toggle and is checked. */
    bool checked(const std::string &id) const noexcept;

    /** @brief The title of @p id now (its dynamic title, if it has one). */
    std::string title(const std::string &id) const noexcept;

    /** @brief Runs the command @p id if it's enabled, then updates the menu bar. False if it didn't run. */
    bool run(const std::string &id) noexcept;

    /**
     * @brief Runs the command whose shortcut is the key pressed in @p e (releases are ignored).
     *
     * The Delete key also runs a "⌫" shortcut, "+" is also the key of "=" (no Shift needed), and
     * the keypad's keys are like the others. While a text field of the window has the keyboard
     * focus, it keeps the keys it handles itself: typing, ⌫, and ⌃A, ⌃C, ⌃X, ⌃V, ⌃Z and ⌃⇧Z.
     *
     * Symbols the layout only has with AltGr or Shift ("[" and "]", or the digits in some) also
     * have the key where a US keyboard has them, unless it's another shortcut's.
     *
     * @return Whether a command was found and ran.
     */
    bool handleKey(const CZKeyboardKeyEvent &e) noexcept;

    /** @brief The id of the command whose shortcut is the key pressed in @p e (see handleKey()), empty if none. */
    std::string match(const CZKeyboardKeyEvent &e) const noexcept;

    /**
     * @brief Sets the menus of the menu bar (see Menu), built at once if there's a bar.
     *
     * Their items are updated each time one opens, and after each command (see update()).
     */
    void setMenuBar(const std::vector<Menu> &menus) noexcept;

    /** @brief Updates the menu bar's items now (titles, enabled, checked), e.g. after a change the menus show. */
    void update() noexcept;

    /** @brief Shows this menu bar in the bar (the window does it when it's activated). */
    void activate() noexcept;

    /**
     * @brief The app these menus are of, when it isn't the one running: e.g. a file chooser shown
     *        for another app, whose name the bar shows with its menus.
     *
     * While they're shown, "About" does nothing (unless it's this app's name) and "Quit" runs
     * @p quit, instead of what MApp::setAbout() and MApp::setQuitHandler() set.
     */
    void setApp(const std::string &name, std::function<void()> quit) noexcept;

    /**
     * @brief Fills a context menu with commands: their titles, shortcuts and states now.
     *
     * Same items as Menu::items ("-", ">Title" … "<"). Hidden: a disabled command with @p hideDisabled.
     */
    void fill(MMenu &menu, const std::vector<std::string> &items, bool hideDisabled = false) noexcept;

    /** @brief Emitted before a command runs (from a menu, its shortcut or run()), with its id. */
    CZSignal<const std::string &> onAboutToRun;

    /** @brief Emitted after a command ran, with its id. */
    CZSignal<const std::string &> onRun;

private:
    /// @cond INTERNAL
    friend class MApp;
    static MCommands *Active() noexcept; // Whose menus the bar shows, if any's
    std::string m_appName;               // See setApp()
    std::function<void()> m_quit;
    struct MenuList;
    void build() noexcept;
    void fillList(MenuList &list) noexcept;
    void aboutToShow(HNClientAPI::HNObject *menu) noexcept;
    MToplevel *m_window;
    std::unordered_map<std::string, Command> m_commands;
    std::vector<std::string> m_order;
    std::vector<Menu> m_menus;
    std::shared_ptr<HNClientAPI::HNTopbar> m_topbar;
    std::vector<std::shared_ptr<HNClientAPI::HNObject>> m_objects;
    std::vector<std::pair<std::string, std::shared_ptr<HNClientAPI::HNAction>>> m_actions;
    std::vector<std::pair<std::string, std::shared_ptr<HNClientAPI::HNToggle>>> m_toggles;
    std::unordered_map<std::string, std::function<std::vector<Item>()>> m_lists;
    std::vector<std::unique_ptr<MenuList>> m_menuLists;
    std::vector<std::pair<std::function<std::string()>, std::shared_ptr<HNClientAPI::HNMenu>>> m_menuTitles;
    /// @endcond
};

#endif // CZ_MCOMMANDS_H
