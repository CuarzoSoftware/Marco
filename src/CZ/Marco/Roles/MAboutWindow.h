#ifndef MABOUTWINDOW_H
#define MABOUTWINDOW_H

#include <CZ/Marco/Roles/MToplevel.h>
#include <CZ/Marco/Nodes/MVibrancyView.h>
#include <CZ/AK/Nodes/AKContainer.h>
#include <CZ/AK/Nodes/AKCoreTextEditor.h>
#include <CZ/AK/Nodes/AKImageFrame.h>
#include <CZ/AK/Nodes/AKText.h>
#include <CZ/AK/Nodes/AKWindowButtonGroup.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

/**
 * @brief The "About This App" window (like macOS's): what the app is, its version and who makes it.
 *
 * [icon]
 * [name (bold)]
 * [version]
 * [description (wrapped)]
 * [details: "Developer", "Contact", "Source Code"... some of them links]
 * [copyright]
 *
 * Its background is blurred (vibrancy, the Popover material), or the window background color
 * where the compositor has no blur.
 *
 * Open it from the bar's "About" item (Heaven's `HNClient::onAbout`), which every app has in its
 * menu: apps don't add one of their own.
 *
 * @code
 * auto about { std::make_unique<MAboutWindow>(MAboutWindow::Info {
 *     .name = "Mail", .version = "0.1.0", .description = "Receive and send email.",
 *     .details = { { "Contact", "me@example.org", "mailto:me@example.org" } } }) };
 * heaven->onAbout.subscribe(app, [&]{ about->open(heaven->activationToken()); });
 * @endcode
 *
 * Escape and Ctrl + W close it.
 */
class CZ::MAboutWindow : public MToplevel
{
public:
    /** @brief A line of the details. */
    struct Detail
    {
        std::string label;
        std::string text;
        std::string url {}; ///< Opened when the text is clicked (empty: not a link)
    };

    struct Info
    {
        std::string name;
        std::string version {};
        std::string description {};
        std::vector<Detail> details {};
        std::string copyright {};
        std::string icon {}; ///< Icon name, if the one of the app's desktop entry (MApp::appId()) isn't found

        /**
         * @brief The one of an app of the Cuarzo desktop: its details (developer, contact, source
         *        code, bugs, license) and copyright are set, the rest isn't.
         *
         * @param repository The app's one at github.com/CuarzoSoftware ("Mail"). Empty: without the lines
         *                   which need it, nor the contact.
         */
        static Info Cuarzo(const std::string &repository) noexcept;
    };

    static constexpr SkScalar Width    { 360.f };
    static constexpr SkScalar Padding  { 28.f };
    static constexpr SkScalar IconSize { 88.f };

    MAboutWindow(const Info &info) noexcept;
    ~MAboutWindow();

    /**
     * @brief Shows it, or brings it to the front if it was shown already.
     *
     * @param activationToken The bar's one (`HNClient::activationToken()`), so the compositor lets it be focused.
     */
    void open(const std::string &activationToken = {}) noexcept;

    /** @brief Opens the links (by default, with the desktop's app for them: `xdg-open`). */
    std::function<void(const std::string &url)> openUrl;

protected:
    void keyboardKeyEvent(const CZKeyboardKeyEvent &e) override;

private:
    class Link;
    MVibrancyView m_main { this }; // The background: the blur, or its fallback color
    AKContainer m_bar { YGFlexDirectionRow, false, &m_main };
    AKWindowButtonGroup m_buttons { &m_bar };
    AKContainer m_body { YGFlexDirectionColumn, false, &m_main };
    AKImageFrame m_icon { &m_body };
    AKText m_name { "", &m_body };
    AKText m_version { "", &m_body };
    AKCoreTextEditor m_description { "", &m_body };
    AKContainer m_details { YGFlexDirectionColumn, false, &m_body };
    AKText m_copyright { "", &m_body };
    std::vector<std::unique_ptr<AKNode>> m_nodes;
};

#endif // MABOUTWINDOW_H
