#include "Window.h"
#include <CZ/Marco/MApp.h>

using namespace CZ;

int main()
{
    // Connects to the compositor
    auto app { MApp::Make() };

    if (!app)
        return 1;

    app->setAppId("org.example.IconBrowser");

    // What the About item of the menu bar shows
    app->setAbout({
        .name = "Icon Browser",
        .version = "1.0",
        .description = "Shows the icons of the installed themes.",
        .icon = "preferences-desktop-theme" });

    Window window;
    window.setMapped(true);

    // Waits for events and handles them, until app->exit() is called
    return app->run();
}
