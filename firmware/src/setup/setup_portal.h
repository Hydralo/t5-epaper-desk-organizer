#pragma once
#include "core/settings.h"

// Opens a Wi-Fi network with a settings page. Restarts the board once saved;
// returns if nobody saved anything for 10 minutes.
// `known` is what there is to show: the page has a picture of it.
void runSetupPortal(const Settings &current, const State &known, Minutes now);
