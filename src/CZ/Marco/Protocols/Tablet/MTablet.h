#ifndef CZ_MTABLET_H
#define CZ_MTABLET_H

#include <CZ/Core/Cuarzo.h>
#include <memory>
#include <vector>

namespace CZ
{
class MCursor;

/**
 * @brief Graphics tablets (tablet-v2): the events of their tools (e.g. a pen), delivered as
 *        CZTabletTool*Event to the scene under them.
 *
 * Kay hands them to the node under the tool and its parents (see AKTablet and AKNode).
 *
 * Also their pads, as CZTabletPad*Event to AKApp while they're on one of the app's surfaces.
 */
namespace MTablet
{
    /// The tablet manager or the seat was bound: gets the seat's tablets once both are.
    void MakeSeat() noexcept;

    /// The tablets and pads plugged in, see MApp::tabletDevices().
    const std::vector<std::shared_ptr<CZInputDevice>> &Devices() noexcept;

    /// The cursor of the tool over one of the app's surfaces, `nullptr` if none.
    MCursor *ActiveCursor() noexcept;
}
}

#endif // CZ_MTABLET_H
