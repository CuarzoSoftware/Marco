#include <CZ/Marco/MDNDOffer.h>
#include <CZ/Marco/MApp.h>
#include <CZ/XDG/XDGUri.h>
#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/Utils/CZFileUtils.h>
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <sys/epoll.h>
#include <unistd.h>
#include <utility>

using namespace CZ;

static constexpr const char *FilesMimeType { "text/uri-list" };
static constexpr UInt32 FilesTimeoutMs { 30000 };

/// What readFilesLater() is reading.
struct FilesReader
{
    std::function<void(std::vector<std::filesystem::path>)> done;
    std::shared_ptr<void> drop;                 // See finishLater()
    std::shared_ptr<CZEventSource> source;
    std::string data;
    CZTimer timer;                              // The end, out of the source's callback: read, or it took too long
};

/// Never destroyed: the event loop may be gone when static objects are.
static std::vector<std::shared_ptr<FilesReader>> &Readers() noexcept
{
    static auto *readers { new std::vector<std::shared_ptr<FilesReader>>() };
    return *readers;
}

const wl_data_offer_listener MDNDOffer::Listener
{
    .offer = MDNDOffer::offer_offer,
    .source_actions = MDNDOffer::offer_source_actions,
    .action = MDNDOffer::offer_action
};

MDNDOffer::MDNDOffer(wl_data_offer *offer) noexcept : m_offer(offer)
{
    wl_data_offer_add_listener(offer, &Listener, this);
}

MDNDOffer::~MDNDOffer() noexcept
{
    if (m_offer)
        wl_data_offer_destroy(m_offer);
}

bool MDNDOffer::hasMimeType(const std::string &mimeType) const noexcept
{
    return std::find(m_mimeTypes.begin(), m_mimeTypes.end(), mimeType) != m_mimeTypes.end();
}

void MDNDOffer::accept(const std::string &mimeType) noexcept
{
    if (m_offer)
        wl_data_offer_accept(m_offer, m_enterSerial, mimeType.empty() ? nullptr : mimeType.c_str());
}

void MDNDOffer::setActions(CZBitset<Action> supported, Action preferred) noexcept
{
    if (m_offer && wl_data_offer_get_version(m_offer) >= 3)
        wl_data_offer_set_actions(m_offer, supported.get(), preferred);
}

Int32 MDNDOffer::receive(const std::string &mimeType) noexcept
{
    Int32 fds[2];

    if (!m_offer || pipe2(fds, O_CLOEXEC) != 0)
        return -1;

    wl_data_offer_receive(m_offer, mimeType.c_str(), fds[1]);
    close(fds[1]);
    wl_display_flush(MApp::Get()->wl.display);
    return fds[0];
}

void MDNDOffer::finish() noexcept
{
    if (m_offer && wl_data_offer_get_version(m_offer) >= 3)
        wl_data_offer_finish(m_offer);
}

std::shared_ptr<void> MDNDOffer::finishLater() noexcept
{
    wl_data_offer *offer { std::exchange(m_offer, nullptr) };

    if (!offer)
        return {};

    // This object is destroyed when the drop signal returns
    wl_data_offer_set_user_data(offer, nullptr);

    return std::shared_ptr<void>(offer, [](void *data) {
        // Destroyed with the connection
        if (!MApp::Get())
            return;

        auto *offer { static_cast<wl_data_offer*>(data) };

        if (wl_data_offer_get_version(offer) >= 3)
            wl_data_offer_finish(offer);

        wl_data_offer_destroy(offer);
        wl_display_flush(MApp::Get()->wl.display);
    });
}

std::vector<std::filesystem::path> MDNDOffer::readFiles(UInt32 timeoutMs, bool *complete) noexcept
{
    if (complete)
        *complete = false;

    const Int32 fd { hasMimeType(FilesMimeType) ? receive(FilesMimeType) : -1 };

    if (fd < 0)
        return {};

    const std::string list { CZFileUtils::ReadAll(fd, timeoutMs, complete) };
    close(fd);
    return XDGUri::ParseList(list);
}

void MDNDOffer::readFilesLater(bool drop, std::function<void(std::vector<std::filesystem::path>)> done) noexcept
{
    const Int32 fd { hasMimeType(FilesMimeType) ? receive(FilesMimeType) : -1 };
    auto reader { std::make_shared<FilesReader>() };
    reader->done = std::move(done);

    if (drop)
        reader->drop = finishLater();

    reader->timer.setCallback([r = reader.get()](CZTimer*){
        auto &readers { Readers() };
        const auto it { std::find_if(readers.begin(), readers.end(), [r](const auto &x){ return x.get() == r; }) };
        const std::shared_ptr<FilesReader> reader { std::move(*it) };
        readers.erase(it);
        const bool complete { !reader->source || reader->source->events() == 0 };
        reader->source.reset();
        reader->drop.reset();
        reader->done(complete ? XDGUri::ParseList(reader->data) : std::vector<std::filesystem::path> {});
    });

    if (fd >= 0)
    {
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
        reader->source = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [r = reader.get()](int fd, UInt32, CZEventSource *source){
            // It's still told that it was closed
            if (source->events() == 0)
                return;

            char buffer[4096];
            ssize_t n;

            while ((n = ::read(fd, buffer, sizeof(buffer))) > 0)
                r->data.append(buffer, size_t(n));

            if (n < 0 && (errno == EAGAIN || errno == EINTR))
                return;

            source->setEvents(0);
            r->timer.start(0);
        });

        if (!reader->source)
            close(fd);
    }

    reader->timer.start(reader->source ? FilesTimeoutMs : 0);
    Readers().push_back(std::move(reader));
}

void MDNDOffer::offer_offer(void *data, wl_data_offer */*offer*/, const char *mimeType)
{
    if (data)
        static_cast<MDNDOffer*>(data)->m_mimeTypes.emplace_back(mimeType);
}

void MDNDOffer::offer_source_actions(void *data, wl_data_offer */*offer*/, UInt32 actions)
{
    if (data)
        static_cast<MDNDOffer*>(data)->m_sourceActions.set(actions);
}

void MDNDOffer::offer_action(void *data, wl_data_offer */*offer*/, UInt32 action)
{
    if (data)
        static_cast<MDNDOffer*>(data)->m_action = static_cast<Action>(action);
}
