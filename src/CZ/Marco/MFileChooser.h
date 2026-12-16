#ifndef CZ_MFILECHOOSER_H
#define CZ_MFILECHOOSER_H

#include <CZ/Marco/Marco.h>
#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZTimer.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct sd_bus_slot;
struct sd_bus_message;
struct zxdg_exported_v2;

/**
 * @brief The desktop's file chooser, to open and save files: the Open and Save dialogs.
 *
 * It asks the XDG desktop portal (org.freedesktop.portal.FileChooser), so the dialog is the
 * desktop's (Cuarzo's Desk, GNOME's...). Given a parent window, the dialog opens over it, as its
 * child (the window is exported with xdg-foreign for that).
 *
 * One request at a time. The answer comes later, through the callback: the chosen files (none if
 * the user cancelled, or there's no portal), and the filter chosen (e.g. the format to save in).
 *
 * @code
 * MFileChooser chooser;
 * MFileChooser::Options options;
 * options.title = "Open";
 * options.filters = { { "Images", { "*.png", "*.jpg" } } };
 * options.multiple = true;
 * chooser.open(&window, options, [](const std::vector<std::filesystem::path> &files, size_t){
 *     for (const auto &file : files) ...
 * });
 * @endcode
 */
class CZ::MFileChooser final : public CZObject
{
public:
    /** @brief Files the dialog shows (and, saving, the format chosen). */
    struct Filter
    {
        std::string name {};                  ///< "PNG Image"
        std::vector<std::string> patterns {}; ///< Glob patterns ("*.png")
        std::vector<std::string> mimeTypes {}; ///< And/or MIME types ("image/png")
    };

    /** @brief What the dialog asks for. */
    struct Options
    {
        std::string title {};       ///< The dialog's title
        std::string acceptLabel {}; ///< Its accept button ("Open", "Export"...; empty: the dialog's own)
        std::vector<Filter> filters {};
        size_t currentFilter { NoFilter }; ///< The filter selected at first (index of filters)
        bool multiple { false };  ///< Open: several files can be chosen
        bool directory { false }; ///< Open: folders are chosen, not files
        std::filesystem::path folder {}; ///< Where it starts (empty: wherever the dialog likes)
        std::string name {};         ///< Save: the name suggested ("Untitled.png")
    };

    static constexpr size_t NoFilter { size_t(-1) };

    /**
     * @brief The answer: the files chosen (none if cancelled) and the index of the filter
     *        selected in the dialog (NoFilter if none or unknown).
     */
    using Callback = std::function<void(const std::vector<std::filesystem::path> &files, size_t filter)>;

    MFileChooser() noexcept;
    ~MFileChooser() noexcept;

    /**
     * @brief Asks the user for files to open (folders with Options::directory).
     *
     * @param parent The window it opens over (nullptr: none).
     * @return false if it can't be asked (busy with another request, no session bus): the
     *         callback is never called then.
     */
    bool open(MToplevel *parent, const Options &options, Callback callback) noexcept;

    /** @brief Asks the user where to save a file (see open()). */
    bool save(MToplevel *parent, const Options &options, Callback callback) noexcept;

    /** @brief Whether a request is waiting for its answer. */
    bool busy() const noexcept { return m_busy; }

    /** @brief Forgets the request (the dialog may stay open, its answer is ignored). */
    void cancel() noexcept;

    /** @brief The local path of a file:// URI (empty for anything else). */
    static std::string UriToPath(std::string_view uri) noexcept;

    /** @brief The file:// URI of an absolute path. */
    static std::string PathToUri(const std::filesystem::path &path) noexcept;

private:
    /// @cond INTERNAL
    bool request(const char *method, MToplevel *parent, const Options &options, Callback callback) noexcept;
    void send() noexcept;
    void response(sd_bus_message *m) noexcept;
    void finish(std::vector<std::filesystem::path> files, size_t filter) noexcept;
    void end() noexcept;

    const char *m_method {};
    Options m_options;
    Callback m_callback;
    std::string m_parentHandle;
    zxdg_exported_v2 *m_exported {};
    CZTimer m_exportTimeout; // Not exported in time: asked without a parent
    sd_bus_slot *m_call {}, *m_response {};
    std::string m_requestPath;
    bool m_busy { false }, m_sent { false };
    /// @endcond
};

#endif // CZ_MFILECHOOSER_H
