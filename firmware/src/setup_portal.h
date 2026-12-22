#pragma once
#include "settings.h"

// Opens a Wi-Fi network with a settings page. Restarts the board once saved;
// returns if nobody saved anything for 10 minutes.
void runSetupPortal(const Settings &current);
