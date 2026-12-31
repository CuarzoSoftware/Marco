#ifndef MDNDOFFER_H
#define MDNDOFFER_H

#include <CZ/Marco/Marco.h>
#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZBitset.h>
#include <wayland-client-protocol.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief Data offered to this client by a drag & drop session (wl_data_offer).
 *
 * Received through the MSurface::onDNDEnter / onDNDMotion / onDNDLeave / onDNDDrop signals of the
 * surface under the pointer. Only valid until the leave or drop signal returns.
 *
 * To be a valid drop target, call accept() with one of the mimeTypes() (and setActions()) when the
 * drag enters or moves. On drop, read the data with receive() and call finish() once it was all read. To read it
 * without blocking, after the signal returned, use finishLater().
 *
 * If they're files, readFilesLater() does it all (or readFiles(), if they're needed right away):
 *
 * @code
 * window.onDNDDrop.subscribe(&window, [&](MDNDOffer &offer, const SkPoint &) {
 *     offer.readFilesLater(true, [](std::vector<std::filesystem::path> files){ open(files); });
 * });
 * @endcode
 */
class CZ::MDNDOffer final : public CZObject
{
public:
    /// Same values as wl_data_device_manager.dnd_action.
    enum Action : UInt32
    {
        NoAction    = 0,
        Copy        = 1,
        Move        = 2,
        Ask         = 4
    };

    /// MIME types offered by the source.
    const std::vector<std::string> &mimeTypes() const noexcept { return m_mimeTypes; }

    /// Whether @p mimeType is one of the mimeTypes().
    bool hasMimeType(const std::string &mimeType) const noexcept;

    /// Actions supported by the source and the one selected by the compositor.
    CZBitset<Action> sourceActions() const noexcept { return m_sourceActions; }

    /// The action selected by the compositor (NoAction until it picks one).
    Action action() const noexcept { return m_action; }

    /// Accepts a MIME type for the drop (an empty string rejects it).
    void accept(const std::string &mimeType) noexcept;

    /// Actions this target supports and prefers (wl_data_device_manager >= 3).
    void setActions(CZBitset<Action> supported, Action preferred) noexcept;

    /**
     * @brief Requests the data in the given MIME type.
     *
     * @return The read end of a pipe the source writes the data to (the caller closes it), or -1.
     */
    Int32 receive(const std::string &mimeType) noexcept;

    /// Tells the source the drop was completed. Only once the data was read: some apps don't send it after this.
    void finish() noexcept;

    /**
     * @brief Keeps the drop unfinished after the drop signal returns, to read the data in the background.
     *
     * It must be called after receive(). The offer can't be used anymore.
     *
     * @return A handle to release (reset) when the data was read or isn't wanted anymore: the drop is finished then.
     */
    std::shared_ptr<void> finishLater() noexcept;

    /**
     * @brief The local files offered (`text/uri-list`), waiting for them.
     *
     * It must not be a drag of this same app: it would wait for itself. It doesn't finish() the drop.
     *
     * @param timeoutMs How long to wait for the source at most.
     * @param complete If it isn't nullptr, whether it sent all of them in time.
     */
    std::vector<std::filesystem::path> readFiles(UInt32 timeoutMs = 1000, bool *complete = nullptr) noexcept;

    /**
     * @brief Reads the local files offered (`text/uri-list`) in the background.
     *
     * @param drop In the drop signal: finishes the drop once they're read, and the offer can't be used anymore. False
     *             while it's still being dragged (e.g. to show what would happen).
     * @param done Called later, from the event loop, with the files (none if there weren't, or the source didn't send
     *             them in 30 seconds). Whatever it uses may be gone by then: see CZWeak.
     */
    void readFilesLater(bool drop, std::function<void(std::vector<std::filesystem::path> files)> done) noexcept;

    /// The underlying wl_data_offer.
    wl_data_offer *offer() const noexcept { return m_offer; }

private:
    friend struct MWlDataDevice;
    MDNDOffer(wl_data_offer *offer) noexcept;
    ~MDNDOffer() noexcept;
    static void offer_offer(void *data, wl_data_offer *offer, const char *mimeType);
    static void offer_source_actions(void *data, wl_data_offer *offer, UInt32 actions);
    static void offer_action(void *data, wl_data_offer *offer, UInt32 action);
    static const wl_data_offer_listener Listener;
    wl_data_offer *m_offer;
    std::vector<std::string> m_mimeTypes;
    CZBitset<Action> m_sourceActions;
    Action m_action { NoAction };
    UInt32 m_enterSerial { 0 };
};

#endif // MDNDOFFER_H
