#ifndef CZ_MAPPREQUEST_H
#define CZ_MAPPREQUEST_H

#include <CZ/Marco/Marco.h>
#include <string>
#include <vector>

/**
 * @brief What an app is asked to do when it's launched: come forward, open files or do something else.
 *
 * For apps with a single instance: launching one again asks the instance already running, which
 * gets the request in its MApp::setRequestHandler(). It's the `org.freedesktop.Application` D-Bus
 * interface, so others (docks, desktops, `gdbus`) can also ask, knowing only the app ID.
 *
 * @code
 * MAppRequest request;
 * request.files = { argv + 1, argv + argc };
 *
 * // Already running: that one opens them
 * if (request.send("org.example.Viewer"))
 *     return 0;
 *
 * auto app { MApp::Make() };
 * app->setAppId("org.example.Viewer");
 * app->setRequestHandler([&](const MAppRequest &request){ window.handle(request); });
 * window.setMapped(true);
 * window.handle(request); // This one's
 * return app->run();
 * @endcode
 */
struct CZ::MAppRequest
{
    /** @brief Files to open: local paths, or URIs of other kinds ("mailto:…"). */
    std::vector<std::string> files {};

    /**
     * @brief What to do ("compose"), empty: just come forward (or open @ref files).
     *
     * Those in the `Actions` of the app's .desktop file should have the same names.
     */
    std::string action {};

    /** @brief What @ref action is about, if anything (e.g. the ID of what it shows). */
    std::vector<std::string> parameters {};

    /**
     * @brief What lets the app take the focus, for MToplevel::activate(). Empty: none.
     *
     * Not needed to send it: it's the one this process was launched with, if any.
     */
    std::string activationToken {};

    /** @brief The parameter @p index, empty if there isn't one. */
    const std::string &parameter(size_t index = 0) const noexcept;

    /**
     * @brief Asks the instance of @p appId already running to do it.
     *
     * Doesn't need an MApp: meant to be called first, from main(). Waits for its answer (2 seconds
     * at most). Files may be relative to the current directory. An action and files can't be asked
     * for at once: the files are then ignored.
     *
     * @return `false` if none is running (or it didn't answer): this process should do it.
     */
    bool send(const std::string &appId) const noexcept;
};

#endif // CZ_MAPPREQUEST_H
