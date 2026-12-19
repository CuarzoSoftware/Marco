#ifndef MTOPLEVEL_H
#define MTOPLEVEL_H

#include <CZ/Marco/Roles/MSurface.h>
#include <CZ/Core/CZWindowState.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Represents a toplevel window.
 *
 * The `MToplevel` class implements the `xdg_toplevel` role within the `xdg_shell` protocol.
 * It is the most common type of window, capable of being maximized, set to fullscreen, minimized, and more.
 *
 * ## Decorations
 *
 * By default, toplevels install MShadowDecorations (rounded corners + shadow) via
 * MSurface::setDecorations(). Remove them with `setDecorations(nullptr)` or replace them with a
 * custom MDecorations subclass. Decorations are automatically disabled (but not removed) while the
 * window is fullscreen or using ServerSide decorations.
 *
 * Request ServerSide decorations with setDecorationMode(). This is asynchronous and may not be
 * supported by the compositor. Handle changes via decorationModeChanged() / onDecorationModeChanged.
 */
class CZ::MToplevel : public MSurface
{
public:

    /**
     * @enum WMCapabilities
     * @brief Enumerates the capabilities supported by the compositor.
     *
     * These capabilities specify the actions that the compositor can handle.
     * Use the following methods to query and handle capability changes:
     * @see wmCapabilities()
     * @see wmCapabilitiesChanged()
     * @see onWMCapabilitiesChanged()
     */
    enum WMCapabilities
    {
        /**
         * @brief Supports displaying the window menu.
         * @see showWindowMenu()
         */
        WindowMenuCap = 1 << 1,

        /**
         * @brief Supports maximizing windows.
         *
         * If unsupported, calling setMaximized() has no effect.
         */
        MaximizeCap = 1 << 2,

        /**
         * @brief Supports fullscreen windows.
         *
         * If unsupported, calling setFullscreen() has no effect.
         */
        FullscreenCap = 1 << 3,

        /**
         * @brief Supports minimizing windows.
         *
         * If unsupported, calling setMinimized() has no effect.
         */
        MinimizeCap = 1 << 4,
    };


    /**
     * @brief Enumerates the available modes for window decorations.
     *
     * @see setDecorationMode()
     * @see decorationModeChanged()
     * @see onDecorationModeChanged()
     * @see enableBuiltinDecorations()
     */
    enum DecorationMode
    {
        /**
         * @brief Indicates that the window uses Client-Side Decorations.
         *
         * In this mode, the client application is responsible for drawing
         * and managing the window's decorations.
         */
        ClientSide = 1,

        /**
         * @brief Indicates that the window uses Server-Side Decorations.
         *
         * In this mode, the server (compositor) is responsible for managing
         * and rendering the window's decorations.
         */
        ServerSide = 2
    };

    /**
     * @brief Default constructor for `MToplevel`.
     */
    MToplevel() noexcept;

    /**
     * @brief Destructor for `MToplevel`.
     */
    ~MToplevel() noexcept;

    /**
     * @brief Retrieves the current window states.
     *
     * Returns a bitset containing the current window states, such as Maximized, Fullscreen, Activated, etc.
     * Individual states can also be checked using helper methods like `maximized()`, `fullscreen()`, etc.
     *
     * @return A bitset representing the current window states.
     * @see windowStateEvent(), onStatesChanged
     */
    CZBitset<CZWindowState> states() const noexcept;

    /**
     * @brief Requests the compositor to maximize or unmaximize the window.
     *
     * The state change is not applied immediately. The compositor will notify the window
     * of the new state via `windowStateEvent()` and `onStatesChanged`.
     *
     * @param maximized If `true`, the window will be maximized, if `false`, it will be unmaximized.
     *
     * Before the window is mapped it's asked too, and again right before it's mapped: its first
     * configure then already has the state, so its first frame is drawn maximized (call it before
     * setMapped(true) for a window that opens maximized).
     * @see suggestedSizeChanged(), windowStateEvent(), onStatesChanged
     */
    void setMaximized(bool maximized) noexcept;

    /**
     * @brief Checks if the window is currently maximized.
     *
     * This is equivalent to calling `states().has(AKMaximized)`.
     *
     * @return `true` if the window is maximized, `false` otherwise.
     */
    bool maximized() const noexcept;

    /**
     * @brief Requests the compositor to set the window to fullscreen or exit fullscreen mode.
     *
     * The state change is not applied immediately. The compositor will notify the window
     * of the new state via `windowStateEvent()` and `onStatesChanged`.
     *
     * @param fullscreen If `true`, the window will be set to fullscreen, if `false`, it will exit fullscreen mode.
     *
     * Before the window is mapped it's asked too: its first configure then already has the state.
     * @param screen The screen on which to display the window in fullscreen mode. If `nullptr`, the compositor will choose the screen.
     * @see suggestedSizeChanged(), windowStateEvent(), onStatesChanged
     */
    void setFullscreen(bool fullscreen, MScreen *screen = nullptr) noexcept;

    /**
     * @brief Checks if the window is currently in fullscreen mode.
     *
     * This is equivalent to calling `states().has(AKFullscreen)`.
     *
     * @return `true` if the window is in fullscreen mode, `false` otherwise.
     */
    bool fullscreen() const noexcept;

    /**
     * @brief Requests the compositor to minimize the window.
     *
     * Note that minimizing is not a window state, and there is no way to query
     * whether the compositor has minimized the window.
     */
    void setMinimized() noexcept;

    /**
     * @brief Sets the minimum size of the window and notifies the compositor.
     *
     * This function updates the minimum dimensions of the window (central node) and communicates
     * the changes to the compositor. Internally, it calls `layout().setMin(Width/Height)`.
     * You should avoid using these layout functions directly.
     *
     * @note Passing 0 for either width or height disables the constraint for that axis.
     *
     * @param size The minimum dimensions (width and height) of the window.
     */
    void setMinSize(const SkISize &size) noexcept;

    /**
     * @brief Retrieves the minimum size of the window.
     *
     * This function returns the current minimum dimensions of the window (central node), as
     * previously set with `setMinSize()`.
     *
     * @return The minimum dimensions (width and height) of the window.
     */
    const SkISize &minSize() const noexcept;

    /**
     * @brief Sets the maximum size of the window and notifies the compositor.
     *
     * This function updates the maximum dimensions of the window (central node) and communicates
     * the changes to the compositor. Internally, it calls `layout().setMax(Width/Height)`.
     * Users should avoid using these layout functions directly.
     *
     * @note Passing 0 for either width or height disables the constraint for that axis.
     *
     * @param size The maximum dimensions (width and height) of the window.
     */
    void setMaxSize(const SkISize &size) noexcept;

    /**
     * @brief Retrieves the maximum size of the window.
     *
     * This function returns the current maximum dimensions of the window (central node), as
     * previously set with `setMaxSize()`.
     *
     * @return The maximum dimensions (width and height) of the window.
     */
    const SkISize &maxSize() const noexcept;


    /**
     * @brief Retrieves the last window size suggested by the compositor.
     *
     * If either the width or height is `0`, it means the compositor is letting the application
     * to decide the size for that axis.
     *
     * @return The suggested window (central node) size.
     */
    const SkISize &suggestedSize() const noexcept;

    /**
     * @brief Retrieves the last bounds suggested by the compositor.
     *
     * If either the width or height is `0`, it means the compositor is letting the application
     * to decide the size for that axis.
     *
     * The bounds can for example correspond to the size of a monitor excluding any panels or other shell components,
     * so that a surface isn't created in a way that it cannot fit.
     *
     * @return The suggested window (central node) bounds.
     */
    const SkISize &suggestedBounds() const noexcept;

    /**
     * @brief Sets the title of the window.
     *
     * @param title The new title for the window.
     * @see onTitleChanged
     */
    void setTitle(const std::string &title);

    /**
     * @brief Retrieves the current window title.
     *
     * The title is set using `setTitle()` and is empty by default.
     *
     * @return The current window title.
     */
    const std::string &title() const noexcept;

    /**
     * @brief The app id of this window, if it isn't the app's (MApp::appId()).
     *
     * E.g. a dialog shown for another app (a portal's file chooser): the compositor and the dock
     * take it as that app's window (its menus show while it's active, see Crystals). Empty (the
     * default): the app's.
     */
    void setAppId(const std::string &appId) noexcept;

    /// The app id the compositor gets: setAppId()'s, or the app's.
    const std::string &appId() const noexcept;

    /**
     * @brief Retrieves the compositor's supported window management capabilities.
     *
     * This function returns a bitset representing the compositor's capabilities,
     * such as support for maximizing, minimizing, fullscreen, and more.
     *
     * @see wmCapabilitiesChanged()
     * @see onWMCapabilitiesChanged
     */
    CZBitset<WMCapabilities> wmCapabilities() const noexcept;

    /**
     * @brief What the app lets the user do with the window through its buttons (AKWindowButtonGroup).
     *
     * All by default. E.g. an app whose windows should only be maximized, never fullscreen, leaves
     * FullscreenCap out: the third window button then maximizes (without holding Alt).
     * It doesn't stop the app itself from calling setFullscreen() and such.
     *
     * @see availableCapabilities()
     */
    void setAllowedCapabilities(CZBitset<WMCapabilities> caps) noexcept;

    /// What the app allows (see setAllowedCapabilities()).
    CZBitset<WMCapabilities> allowedCapabilities() const noexcept;

    /**
     * @brief What can be done with the window, as its window buttons show it (unavailable ones are
     *        gray).
     *
     * What the compositor supports (wmCapabilities()) and the app allows (allowedCapabilities()),
     * except:
     * - A window of a fixed size (the same min and max size) can't be maximized or made fullscreen.
     * - A child window (with a parent toplevel) can't be made fullscreen: the compositor
     *   (Crystals) ignores it.
     */
    CZBitset<WMCapabilities> availableCapabilities() const noexcept;

    /**
     * @brief Requests the compositor to display the window menu at a specific position.
     *
     * This function triggers the compositor to show the window menu, typically used
     * for window management actions, at the specified position.
     *
     * @param event The input event that caused the request, such as a right-click.
     * @param pos The position within the central node where the window menu should be displayed.
     *
     * @return `true` if the request is successful, `false` otherwise.
     */
    bool showWindowMenu(const CZInputEvent &event, const SkIPoint &pos) noexcept;

    /**
     * @brief Asks the compositor to activate the window (focus it and bring it to the front).
     *
     * E.g. an app asked to open something already shown in one of its windows. Uses xdg-activation:
     * the compositor decides, and usually only accepts it if the app is the one being used (its
     * latest pointer button or key event, sent as the trigger, went to one of its surfaces).
     *
     * Asynchronous: the window is activated (or not) after the compositor answers.
     *
     * @param token An activation token from another app (e.g. the startup id it passed along with a
     *              request to show something), used instead of asking for one. Empty: asks for one.
     *
     * @return `false` if the compositor doesn't support xdg-activation or the window isn't mapped.
     */
    bool activate(const std::string &token = {}) noexcept;

    /**
     * @brief Retrieves the current decoration mode of the window.
     *
     * This function returns the decoration mode, which specifies whether the
     * window is using client-side or server-side decorations.
     *
     * @return The current decoration mode of the type `DecorationMode`.
     * @see setDecorationMode()
     */
    DecorationMode decorationMode() const noexcept;

    /**
     * @brief Sets the decoration mode for the window.
     *
     * This function allows you to set whether the window should use client-side
     * or server-side decorations. The state change might not be applied immediately,
     * as it depends on the compositor's capabilities.
     *
     * @param mode The decoration mode to set, of type `DecorationMode`.
     * @see decorationMode(), onDecorationModeChanged
     */
    void setDecorationMode(DecorationMode mode) noexcept;

    /**
     * @brief Sets the parent toplevel window for the current window.
     *
     * Child toplevels are tipically used to display modals, the compositor will always
     * place child toplevels on top of the parent.
     *
     * @note Toplevels can only be children of other toplevels.
     *
     * @param parent A pointer to the parent `MToplevel` window. Passing `nullptr` removes the parent-child relationship.
     * @return `true` if the parent toplevel was successfully set, `false` otherwise.
     * @see parentToplevel(), childToplevels()
     */
    bool setParentToplevel(MToplevel *parent) noexcept;

    /**
     * @brief Retrieves the parent toplevel window of the current window.
     *
     * @return A pointer to the parent `MToplevel` window, or `nullptr` if none is set.
     * @see setParentToplevel(), childToplevels()
     */
    MToplevel *parentToplevel() const noexcept;

    /**
     * @brief Makes a window of another app the parent of this one (xdg-foreign v2).
     *
     * @p handle is what that app got exporting its window (zxdg_exported_v2), e.g. the
     * `wayland:<handle>` parent window of a portal request (a file chooser over the app that opened
     * it). Like with setParentToplevel(), the compositor keeps this window over that one.
     *
     * A parent set with setParentToplevel() takes precedence. The relationship ends if the other
     * app's window goes away (foreignParent() becomes empty), or passing an empty @p handle.
     *
     * @return `false` if the compositor doesn't support xdg-foreign v2 (nothing changes).
     */
    bool setForeignParent(const std::string &handle) noexcept;

    /** @brief The handle given to setForeignParent() while it's valid (empty: none). */
    const std::string &foreignParent() const noexcept;

    /**
     * @brief Retrieves the set of child toplevel windows associated with the current window.
     *
     * This function returns a collection of all toplevel windows that are children of
     * the current window.
     *
     * @return An unordered set of pointers to the child `MToplevel` windows.
     * @see setParentToplevel(), parentToplevel()
     */
    const std::unordered_set<MToplevel*> &childToplevels() const noexcept;

    /** @brief The popups whose parent (MPopup::setParent()) is this window. */
    const std::unordered_set<MPopup*> &childPopups() const noexcept;

    /* App helpers */

    /**
     * @brief Runs @p fn from the event loop, once the current event is handled (e.g. a click that
     *        closes what was clicked). Dropped if the window is destroyed first.
     */
    void later(std::function<void()> fn) noexcept;

    /**
     * @brief Opens @p dialog over the window, which owns it until it's closed or another one is
     *        shown (one at a time: the previous one is closed).
     *
     * nullptr destroys the one there is (e.g. in the destructor of a window whose dialogs use its members).
     */
    void showDialog(std::unique_ptr<MDialog> dialog) noexcept;

    /** @brief The dialog shown with showDialog(), nullptr if none. */
    MDialog *dialog() const noexcept;

    /** @brief Shows a message with an OK button (see showDialog() and MDialog::SetDefaultIcon()). */
    void tell(const std::string &title, const std::string &message) noexcept;

    /**
     * @brief Asks a question: @p then gets the index of the button clicked, from the event loop.
     *
     * The first button cancels (also Escape and closing it), the last one is the default one
     * (Return), like macOS's: { "Cancel", "Delete" }.
     */
    void ask(const std::string &title, const std::string &message, const std::vector<std::string> &buttons,
             std::function<void(size_t button)> then) noexcept;

    /**
     * @brief Asks for a text (e.g. a name): @p then gets it, from the event loop. It isn't accepted empty.
     *
     * @param placeholder Shown in the field while it's empty ("Name").
     * @param text What the field has at first (selected).
     * @param accept The default button ("Rename").
     * @return The field, to set it up (e.g. AKTextInput::setPasswordMode()). It lives as long as dialog().
     */
    AKTextInput &prompt(const std::string &title, const std::string &message, const std::string &placeholder, const std::string &text,
                        const std::string &accept, std::function<void(const std::string &text)> then) noexcept;

    /**
     * @brief Shows a context menu at the pointer, opened by the press @p e: @p fill adds its items
     *        (e.g. MCommands::fill()), once the press reached the window.
     *
     * One at a time, owned by the window. A press closes the window's popups after its views got
     * it, so a menu opened straight from one would be closed at once.
     */
    void showMenu(const CZPointerButtonEvent &e, std::function<void(MMenu &menu)> fill) noexcept;

    /**
     * @brief A click on something that doesn't take the keyboard (or mapping the window) gives
     *        the keyboard to the window, so its shortcuts keep coming (see MCommands). Off by default.
     */
    void setKeepsKeyboardFocus(bool keeps) noexcept;

    /** @brief See setKeepsKeyboardFocus(). */
    bool keepsKeyboardFocus() const noexcept;

    /**
     * @brief Signal emitted when the window states change.
     *
     * This signal is triggered by the default implementation of `windowStateEvent()`.
     */
    CZSignal<const CZWindowStateEvent&> onStatesChanged;

    /**
     * @brief Signal emitted when the window title changes.
     *
     * This signal is triggered after calling `setTitle()` with a new title.
     */
    CZSignal<> onTitleChanged;

    /**
     * @brief Signal triggered when the compositor requests to close the window.
     *
     * To ignore the request, call `event->ignore()`.
     *
     * If the request is not ignored, the toplevel window will be unmapped (see setMapped()) but not
     * destroyed.
     */
    CZSignal<const CZCloseEvent&> onBeforeClose;

    /**
     * @brief Signal emitted when the suggested window size changes.
     *
     * This signal is triggered when the compositor suggests a new size for the window.
     * It can occur before the window is mapped or when the compositor updates its size suggestion.
     *
     * @see suggestedSize(), suggestedSizeChanged()
     */
    CZSignal<> onSuggestedSizeChanged;

    /**
     * @brief Signal emitted when the suggested window bounds change.
     *
     * This signal is triggered when the compositor suggests new bounds for the window.
     * Suggested bounds typically exclude areas occupied by shell components like panels
     * to ensure the window fits within the usable space.
     *
     * @see suggestedBounds(), suggestedBoundsChanged()
     */
    CZSignal<> onSuggestedBoundsChanged;

    /**
     * @brief Signal emitted when the compositor's window management capabilities change.
     *
     * This signal notifies the application of updates to the compositor's supported
     * capabilities, such as maximizing, minimizing, or other window states.
     *
     * @see wmCapabilities(), wmCapabilitiesChanged()
     */
    CZSignal<> onWMCapabilitiesChanged;

    /**
     * @brief Signal emitted when the window's decoration mode changes.
     *
     * This signal is triggered when the decoration mode switches between client-side
     * and server-side decorations, allowing applications to react accordingly.
     *
     * @see setDecorationMode(), decorationMode(), decorationModeChanged()
     */
    CZSignal<> onDecorationModeChanged;

    /// @cond INTERNAL
    class Imp;
    Imp *imp() const noexcept;
    /// @endcond

protected:

    /**
     * @brief Handles changes in the compositor's window management capabilities.
     *
     * This virtual method is called when the compositor notifies the application
     * of changes in its supported window management capabilities.
     * By default, it triggers the `onWMCapabilitiesChanged` signal.
     */
    virtual void wmCapabilitiesChanged();

    /**
     * @brief Handles changes in the window's decoration mode.
     *
     * This virtual method is called when the window's decoration mode changes,
     * such as switching between client-side and server-side decorations.
     * By default, it triggers the `onDecorationModeChanged` signal.
     */
    virtual void decorationModeChanged();

    /**
     * @brief Notifies the window that the compositor has suggested a new size.
     *
     * This method is triggered before the window is mapped and whenever the compositor
     * suggests a new size, such as after a maximize or fullscreen request.
     *
     * While it is generally advisable to follow the compositor's suggestions, they can be ignored.
     *
     * @see suggestedSize()
     */
    virtual void suggestedSizeChanged();

    /**
     * @brief Notifies the window that the compositor has suggested new bounds.
     *
     * This method could be triggered before the window is mapped and whenever the compositor
     * suggests new bounds.
     *
     * @see suggestedBounds()
     */
    virtual void suggestedBoundsChanged();

    /**
     * @brief Handles changes in the window states.
     *
     * This method is called when the window states change. By default, it triggers the
     * `onStatesChanged` signal.
     *
     * @param event The event containing the state changes.
     */
    void windowStateEvent(const CZWindowStateEvent &event) override;
    void pointerButtonEvent(const CZPointerButtonEvent &event) override;

    /**
     * @brief Watches the pointer events of rootNode() to start interactive resizes and moves.
     *
     * A left click near the edges of the central node starts an `xdg_toplevel.resize`, and over a
     * node with the `UCWindowMove` capability near its top an `xdg_toplevel.move`. A double click there
     * toggles maximized instead (see CZMouseSettings::DoubleClickMs()), unless fullscreen. Pointer moves update the resize
     * cursor. Subclasses overriding it must call `MToplevel::eventFilter()`.
     */
    bool eventFilter(const CZEvent &event, CZObject &object) noexcept override;
    bool event(const CZEvent &e) noexcept override;
    /// @cond INTERNAL
    void onUpdate() noexcept override;
    /// @endcond

private:
    std::unique_ptr<Imp> m_imp;
    void render() noexcept;
    // Enables decorations only while ClientSide and not fullscreen; called on those state changes.
    void applyDecorationsState() noexcept;
    // Updates the default shadow's radius/offset from the activation state (active vs inactive).
    void updateShadowParams() noexcept;
    // Re-applies the decoration state (incl. border radius) when decorations are added/removed.
    void decorationsChanged() noexcept override;
};

#endif // MTOPLEVEL_H
