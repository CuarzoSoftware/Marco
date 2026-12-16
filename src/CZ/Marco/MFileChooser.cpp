#include <CZ/Marco/MFileChooser.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Protocols/XdgForeign/xdg-foreign-unstable-v2-client.h>
#include <CZ/Core/CZBus.h>
#include <CZ/Core/CZTime.h>
#include <systemd/sd-bus.h>
#include <wayland-client.h>
#include <cctype>
#include <cstring>

using namespace CZ;
namespace fs = std::filesystem;

static constexpr const char *PortalName { "org.freedesktop.portal.Desktop" };
static constexpr const char *PortalPath { "/org/freedesktop/portal/desktop" };

// How long a parent window's handle is waited for (xdg-foreign): asked without a parent after
static constexpr UInt32 ExportTimeoutMs { 300 };

/* The xdg-foreign exporter, bound from a registry of its own the first time it's needed (Marco
 * binds the importer only). Kept for the app's life. */
static wl_registry *s_registry {};
static zxdg_exporter_v2 *s_exporter {};

static const wl_registry_listener RegistryListener {
    .global = [](void *, wl_registry *registry, UInt32 name, const char *interface, UInt32) {
        if (!s_exporter && strcmp(interface, zxdg_exporter_v2_interface.name) == 0)
            s_exporter = static_cast<zxdg_exporter_v2*>(wl_registry_bind(registry, name, &zxdg_exporter_v2_interface, 1));
    },
    .global_remove = [](void *, wl_registry *, UInt32) {}
};

static zxdg_exporter_v2 *Exporter() noexcept
{
    if (s_exporter || s_registry)
        return s_exporter;

    auto app { MApp::Get() };

    if (!app || !app->wl.display)
        return nullptr;

    s_registry = wl_display_get_registry(app->wl.display);

    if (!s_registry)
        return nullptr;

    wl_registry_add_listener(s_registry, &RegistryListener, nullptr);
    wl_display_roundtrip(app->wl.display); // The globals, now
    return s_exporter;
}

std::string MFileChooser::PathToUri(const std::filesystem::path &path) noexcept
{
    static constexpr char hex[] { "0123456789ABCDEF" };
    std::string uri { "file://" };

    for (const unsigned char c : path.string())
    {
        if ((c < 128 && std::isalnum(c)) || strchr("/-._~", c))
            uri += char(c);
        else
        {
            uri += '%';
            uri += hex[c >> 4];
            uri += hex[c & 15];
        }
    }

    return uri;
}

std::string MFileChooser::UriToPath(std::string_view uri) noexcept
{
    if (!uri.starts_with("file://"))
        return {};

    uri.remove_prefix(7);

    // file://host/path: only local ones
    if (const auto slash { uri.find('/') }; slash == std::string_view::npos)
        return {};
    else
        uri.remove_prefix(slash);

    std::string path;

    for (size_t i = 0; i < uri.size(); i++)
    {
        if (uri[i] == '%' && i + 2 < uri.size() && std::isxdigit(static_cast<unsigned char>(uri[i + 1])) && std::isxdigit(static_cast<unsigned char>(uri[i + 2])))
        {
            path += char(std::stoi(std::string(uri.substr(i + 1, 2)), nullptr, 16));
            i += 2;
        }
        else
            path += uri[i];
    }

    return path;
}

MFileChooser::MFileChooser() noexcept
{
    m_exportTimeout.setCallback([this](CZTimer*){
        MLog(CZWarning, CZLN, "The window wasn't exported in time: the file chooser opens without a parent");
        send();
    });
}

MFileChooser::~MFileChooser() noexcept
{
    m_callback = nullptr;
    end();
}

void MFileChooser::cancel() noexcept
{
    m_callback = nullptr;
    end();
}

void MFileChooser::end() noexcept
{
    m_exportTimeout.stop();

    if (m_exported)
        zxdg_exported_v2_destroy(m_exported);

    if (m_call)
        sd_bus_slot_unref(m_call);

    if (m_response)
        sd_bus_slot_unref(m_response);

    m_exported = nullptr;
    m_call = m_response = nullptr;
    m_requestPath.clear();
    m_parentHandle.clear();
    m_busy = m_sent = false;
}

bool MFileChooser::open(MToplevel *parent, const Options &options, Callback callback) noexcept
{
    return request("OpenFile", parent, options, std::move(callback));
}

bool MFileChooser::save(MToplevel *parent, const Options &options, Callback callback) noexcept
{
    return request("SaveFile", parent, options, std::move(callback));
}

bool MFileChooser::request(const char *method, MToplevel *parent, const Options &options, Callback callback) noexcept
{
    if (m_busy)
        return false;

    if (!CZBus::GetOrMakeUser())
    {
        MLog(CZError, CZLN, "No session bus: the file chooser can't be opened");
        return false;
    }

    m_method = method;
    m_options = options;
    m_callback = std::move(callback);
    m_busy = true;
    m_sent = false;

    // The parent's handle first (it comes a moment later), then the request
    if (parent && parent->wlSurface() && Exporter())
    {
        m_exported = zxdg_exporter_v2_export_toplevel(s_exporter, parent->wlSurface());

        if (m_exported)
        {
            static const zxdg_exported_v2_listener listener {
                .handle = [](void *data, zxdg_exported_v2 *, const char *handle) {
                    auto &self { *static_cast<MFileChooser*>(data) };

                    if (self.m_sent)
                        return;

                    self.m_parentHandle = handle ? std::string("wayland:") + handle : std::string();
                    self.m_exportTimeout.stop();
                    self.send();
                }
            };

            zxdg_exported_v2_add_listener(m_exported, &listener, this);
            m_exportTimeout.start(ExportTimeoutMs);
            wl_display_flush(MApp::Get()->wl.display);
            return true;
        }
    }

    send();
    return m_busy;
}

void MFileChooser::send() noexcept
{
    if (m_sent || !m_busy)
        return;

    m_sent = true;
    auto busObj { CZBus::GetOrMakeUser() };

    if (!busObj)
    {
        finish({}, NoFilter);
        return;
    }

    sd_bus *bus { busObj->bus() };
    const Options &o { m_options };
    const bool opening { strcmp(m_method, "OpenFile") == 0 };

    // The answer: a Response signal from the request object (its path comes with the call's reply)
    int ret { sd_bus_match_signal_async(bus, &m_response, PortalName, nullptr, "org.freedesktop.portal.Request", "Response",
        [](sd_bus_message *m, void *data, sd_bus_error*) -> int {
            static_cast<MFileChooser*>(data)->response(m);
            return 0;
        }, nullptr, this) };

    sd_bus_message *m {};

    if (ret >= 0)
        ret = sd_bus_message_new_method_call(bus, &m, PortalName, PortalPath, "org.freedesktop.portal.FileChooser", m_method);

    // (parent window, title, options)
    if (ret >= 0) ret = sd_bus_message_append(m, "ss", m_parentHandle.c_str(), o.title.c_str());
    if (ret >= 0) ret = sd_bus_message_open_container(m, 'a', "{sv}");
    if (ret >= 0) ret = sd_bus_message_append(m, "{sv}", "handle_token", "s", ("marco" + std::to_string(CZTime::Ms())).c_str());
    if (ret >= 0) ret = sd_bus_message_append(m, "{sv}", "modal", "b", 1);

    if (ret >= 0 && !o.acceptLabel.empty())
        ret = sd_bus_message_append(m, "{sv}", "accept_label", "s", o.acceptLabel.c_str());

    if (ret >= 0 && opening)
        ret = sd_bus_message_append(m, "{sv}", "multiple", "b", int(o.multiple));

    if (ret >= 0 && opening && o.directory)
        ret = sd_bus_message_append(m, "{sv}", "directory", "b", 1);

    if (ret >= 0 && !opening && !o.name.empty())
        ret = sd_bus_message_append(m, "{sv}", "current_name", "s", o.name.c_str());

    // current_folder: a NUL terminated byte array
    if (ret >= 0 && !o.folder.empty())
    {
        const std::string f { o.folder.string() };
        ret = sd_bus_message_open_container(m, 'e', "sv");
        if (ret >= 0) ret = sd_bus_message_append(m, "s", "current_folder");
        if (ret >= 0) ret = sd_bus_message_open_container(m, 'v', "ay");
        if (ret >= 0) ret = sd_bus_message_append_array(m, 'y', f.c_str(), f.size() + 1);
        if (ret >= 0) ret = sd_bus_message_close_container(m);
        if (ret >= 0) ret = sd_bus_message_close_container(m);
    }

    // A filter: (sa(us)), its name and its patterns ((0, glob)) and MIME types ((1, type))
    const auto appendFilter { [m](const Filter &f) -> int {
        int r { sd_bus_message_open_container(m, 'r', "sa(us)") };
        if (r >= 0) r = sd_bus_message_append(m, "s", f.name.c_str());
        if (r >= 0) r = sd_bus_message_open_container(m, 'a', "(us)");

        for (const std::string &glob : f.patterns)
            if (r >= 0)
                r = sd_bus_message_append(m, "(us)", 0u, glob.c_str());

        for (const std::string &type : f.mimeTypes)
            if (r >= 0)
                r = sd_bus_message_append(m, "(us)", 1u, type.c_str());

        if (r >= 0) r = sd_bus_message_close_container(m);
        if (r >= 0) r = sd_bus_message_close_container(m);
        return r;
    } };

    if (ret >= 0 && !o.filters.empty())
    {
        ret = sd_bus_message_open_container(m, 'e', "sv");
        if (ret >= 0) ret = sd_bus_message_append(m, "s", "filters");
        if (ret >= 0) ret = sd_bus_message_open_container(m, 'v', "a(sa(us))");
        if (ret >= 0) ret = sd_bus_message_open_container(m, 'a', "(sa(us))");

        for (const Filter &f : o.filters)
            if (ret >= 0)
                ret = appendFilter(f);

        if (ret >= 0) ret = sd_bus_message_close_container(m);
        if (ret >= 0) ret = sd_bus_message_close_container(m);
        if (ret >= 0) ret = sd_bus_message_close_container(m);

        if (ret >= 0 && o.currentFilter < o.filters.size())
        {
            ret = sd_bus_message_open_container(m, 'e', "sv");
            if (ret >= 0) ret = sd_bus_message_append(m, "s", "current_filter");
            if (ret >= 0) ret = sd_bus_message_open_container(m, 'v', "(sa(us))");
            if (ret >= 0) ret = appendFilter(o.filters[o.currentFilter]);
            if (ret >= 0) ret = sd_bus_message_close_container(m);
            if (ret >= 0) ret = sd_bus_message_close_container(m);
        }
    }

    if (ret >= 0) ret = sd_bus_message_close_container(m);

    if (ret >= 0)
        ret = sd_bus_call_async(bus, &m_call, m, [](sd_bus_message *reply, void *data, sd_bus_error*) -> int {
            auto &self { *static_cast<MFileChooser*>(data) };
            const char *path {};

            if (sd_bus_message_is_method_error(reply, nullptr) || sd_bus_message_read(reply, "o", &path) < 0 || !path)
            {
                const sd_bus_error *error { sd_bus_message_get_error(reply) };
                MLog(CZError, CZLN, "The file chooser couldn't be opened: {}", error && error->message ? error->message : "bad reply");
                self.finish({}, NoFilter);
                return 0;
            }

            self.m_requestPath = path;
            return 0;
        }, this, 0);

    if (m)
        sd_bus_message_unref(m);

    if (ret < 0)
    {
        MLog(CZError, CZLN, "The file chooser couldn't be asked for: {}", strerror(-ret));
        finish({}, NoFilter);
        return;
    }

    sd_bus_flush(bus);
}

void MFileChooser::finish(std::vector<fs::path> files, size_t filter) noexcept
{
    auto callback { std::move(m_callback) };
    end();

    if (callback)
        callback(files, filter);
}

void MFileChooser::response(sd_bus_message *m) noexcept
{
    const char *path { sd_bus_message_get_path(m) };

    if (!m_busy || m_requestPath.empty() || !path || m_requestPath != path)
        return;

    UInt32 response { 2 };
    std::vector<fs::path> files;
    size_t filter { NoFilter };

    // (response, results): 0 if chosen, results["uris"] = as, results["current_filter"] = (sa(us))
    if (sd_bus_message_read(m, "u", &response) >= 0 && response == 0 && sd_bus_message_enter_container(m, 'a', "{sv}") >= 0)
    {
        while (sd_bus_message_enter_container(m, 'e', "sv") > 0)
        {
            const char *key {};

            if (sd_bus_message_read(m, "s", &key) < 0 || !key)
                sd_bus_message_skip(m, "v");
            else if (std::string_view(key) == "uris" && sd_bus_message_enter_container(m, 'v', "as") >= 0)
            {
                if (sd_bus_message_enter_container(m, 'a', "s") >= 0)
                {
                    const char *uri {};

                    while (sd_bus_message_read(m, "s", &uri) > 0)
                        if (const std::string file { UriToPath(uri) }; !file.empty())
                            files.emplace_back(file);

                    sd_bus_message_exit_container(m);
                }

                sd_bus_message_exit_container(m);
            }
            else if (std::string_view(key) == "current_filter" && sd_bus_message_enter_container(m, 'v', "(sa(us))") >= 0)
            {
                const char *name {};

                // Known by its name
                if (sd_bus_message_enter_container(m, 'r', "sa(us)") >= 0)
                {
                    if (sd_bus_message_read(m, "s", &name) >= 0 && name)
                        for (size_t i = 0; i < m_options.filters.size(); i++)
                            if (m_options.filters[i].name == name)
                            {
                                filter = i;
                                break;
                            }

                    sd_bus_message_skip(m, "a(us)");
                    sd_bus_message_exit_container(m);
                }

                sd_bus_message_exit_container(m);
            }
            else
                sd_bus_message_skip(m, "v");

            sd_bus_message_exit_container(m);
        }
    }

    finish(std::move(files), filter);
}
