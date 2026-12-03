#include "core/game/Console.h"

// Flat's side of the console capture: none yet, as no call site of flat's ConsoleLog::Print is known.
namespace f4cf::game::console::internal
{
    /**
     * Logs that the console's output is not copied on flat; executeCommand still gives commands.
     */
    bool installCapture()
    {
        logger::warn("console capture not installed: its call site is Fallout 4 VR's only");
        return false;
    }
}
