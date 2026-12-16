#include <CZ/Marco/MAppRequest.h>
#include <CZ/Marco/MApp.h>
#include <CZ/Marco/MFileChooser.h>
#include <CZ/Marco/MLog.h>
#include <CZ/Core/CZBus.h>
#include <CZ/Core/CZTimer.h>
#include <systemd/sd-bus.h>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>

using namespace CZ;

static constexpr const char *kInterface { "org.freedesktop.Application" };

// "org.cuarzo.My-App": "/org/cuarzo/My_App" (Desktop Entry specification, D-Bus activation)
static std::string PathOf(const std::string &appId) noexcept
{
    std::string path { "/" + appId };
    std::replace(path.begin(), path.end(), '.', '/');
    std::replace(path.begin(), path.end(), '-', '_');
    return path;
}

// "mailto:someone", not "notes: today.txt" nor "/a:b"
static bool IsUri(const std::string &text) noexcept
{
    const size_t colon { text.find(':') };

    return colon != std::string::npos && colon > 1 && colon + 1 < text.size() && std::isalpha(static_cast<unsigned char>(text[0])) &&
        std::all_of(text.begin(), text.begin() + colon, [](unsigned char c){ return std::isalnum(c) || c == '+' || c == '-' || c == '.'; });
}

static std::string ToUri(const std::string &file) noexcept
{
    std::error_code ec;

    // A file that exists, even if its name looks like a URI
    if (IsUri(file) && !std::filesystem::exists(file, ec))
        return file;

    return MFileChooser::PathToUri(std::filesystem::absolute(file, ec));
}

const std::string &MAppRequest::parameter(size_t index) const noexcept
{
    static const std::string none;
    return index < parameters.size() ? parameters[index] : none;
}

/* ---------------------------------------- Asking ---------------------------------------- */

bool MAppRequest::send(const std::string &appId) const noexcept
{
    // A connection of its own: there may not be an MApp (nor CZCore) yet
    sd_bus *bus { nullptr };

    if (sd_bus_open_user(&bus) < 0)
        return false;

    const char *method { !action.empty() ? "ActivateAction" : !files.empty() ? "Open" : "Activate" };
    sd_bus_message *call { nullptr };
    sd_bus_error error SD_BUS_ERROR_NULL;
    bool ok { sd_bus_message_new_method_call(bus, &call, appId.c_str(), PathOf(appId).c_str(), kInterface, method) >= 0 &&
              sd_bus_message_set_auto_start(call, false) >= 0 };

    if (!action.empty())
    {
        ok = ok && sd_bus_message_append(call, "s", action.c_str()) >= 0 && sd_bus_message_open_container(call, 'a', "v") >= 0;

        for (const std::string &parameter : parameters)
            ok = ok && sd_bus_message_append(call, "v", "s", parameter.c_str()) >= 0;

        ok = ok && sd_bus_message_close_container(call) >= 0;
    }
    else if (!files.empty())
    {
        ok = ok && sd_bus_message_open_container(call, 'a', "s") >= 0;

        for (const std::string &file : files)
            ok = ok && sd_bus_message_append(call, "s", ToUri(file).c_str()) >= 0;

        ok = ok && sd_bus_message_close_container(call) >= 0;
    }

    // The platform data
    std::string token { activationToken };

    if (token.empty())
        for (const char *variable : { "XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID" })
            if (const char *value { getenv(variable) }; token.empty() && value)
                token = value;

    if (token.empty())
        ok = ok && sd_bus_message_append(call, "a{sv}", 0) >= 0;
    else
        ok = ok && sd_bus_message_append(call, "a{sv}", 2, "activation-token", "s", token.c_str(), "desktop-startup-id", "s", token.c_str()) >= 0;

    ok = ok && sd_bus_call(bus, call, 2000000, &error, nullptr) >= 0;

    sd_bus_error_free(&error);
    sd_bus_message_unref(call);
    sd_bus_flush_close_unref(bus);
    return ok;
}

/* ---------------------------------------- Being asked ---------------------------------------- */

static std::function<void(const MAppRequest &)> s_handler;
static std::shared_ptr<CZBus> s_bus;
static sd_bus_slot *s_object { nullptr };

// The token in the platform data (a{sv})
static std::string ReadToken(sd_bus_message *m) noexcept
{
    std::string token;

    if (sd_bus_message_enter_container(m, 'a', "{sv}") < 0)
        return token;

    while (sd_bus_message_enter_container(m, 'e', "sv") > 0)
    {
        const char *key {}, *value {};

        if (sd_bus_message_read(m, "s", &key) < 0)
            break;

        const bool wanted { !strcmp(key, "activation-token") || (!strcmp(key, "desktop-startup-id") && token.empty()) };

        // Others are of any type
        if (wanted && sd_bus_message_peek_type(m, nullptr, nullptr) > 0 && sd_bus_message_read(m, "v", "s", &value) >= 0)
            token = value;
        else if (sd_bus_message_skip(m, "v") < 0)
            break;

        sd_bus_message_exit_container(m);
    }

    return token;
}

static int Received(sd_bus_message *m, MAppRequest &&request) noexcept
{
    request.activationToken = ReadToken(m);

    // From the event loop (not inside the bus callback)
    CZTimer::OneShot(0, [request = std::move(request)](CZTimer*){
        if (s_handler)
            s_handler(request);
    });

    return sd_bus_reply_method_return(m, "");
}

static int ActivateMethod(sd_bus_message *m, void *, sd_bus_error *)
{
    return Received(m, {});
}

static int OpenMethod(sd_bus_message *m, void *, sd_bus_error *)
{
    MAppRequest request;
    const char *uri {};

    if (sd_bus_message_enter_container(m, 'a', "s") < 0)
        return -EINVAL;

    while (sd_bus_message_read(m, "s", &uri) > 0)
    {
        const std::string path { MFileChooser::UriToPath(uri) };
        request.files.emplace_back(path.empty() ? uri : path);
    }

    sd_bus_message_exit_container(m);
    return Received(m, std::move(request));
}

static int ActivateActionMethod(sd_bus_message *m, void *, sd_bus_error *)
{
    MAppRequest request;
    const char *action {}, *type {};

    if (sd_bus_message_read(m, "s", &action) < 0 || sd_bus_message_enter_container(m, 'a', "v") < 0)
        return -EINVAL;

    request.action = action;

    while (sd_bus_message_peek_type(m, nullptr, &type) > 0)
    {
        const char *value {};

        if (type && !strcmp(type, "s") && sd_bus_message_read(m, "v", "s", &value) >= 0)
            request.parameters.emplace_back(value);
        else if (sd_bus_message_skip(m, "v") < 0)
            return -EINVAL;
    }

    sd_bus_message_exit_container(m);
    return Received(m, std::move(request));
}

static const sd_bus_vtable kVTable[] {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("Activate", "a{sv}", "", ActivateMethod, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("Open", "asa{sv}", "", OpenMethod, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("ActivateAction", "sava{sv}", "", ActivateActionMethod, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_VTABLE_END
};

void MApp::setRequestHandler(std::function<void(const MAppRequest &)> handler) noexcept
{
    s_handler = std::move(handler);
    s_object = sd_bus_slot_unref(s_object);

    if (!s_handler || m_appId.empty())
    {
        s_bus.reset();
        return;
    }

    if (!s_bus)
        s_bus = CZBus::GetOrMakeUser();

    if (!s_bus)
        return;

    if (const int r { sd_bus_add_object_vtable(s_bus->bus(), &s_object, PathOf(m_appId).c_str(), kInterface, kVTable, nullptr) }; r < 0)
        MLog(CZWarning, CZLN, "Can't export {} for {}: {}", kInterface, m_appId, strerror(-r));
}
