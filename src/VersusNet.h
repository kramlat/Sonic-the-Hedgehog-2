#pragma once
#include <stdbool.h>
#include "Backend/NetPlay.h"

// The network versus session while a match is on: the menus hand their connected session over (Adopt), and from then on every ReadJoypads is one lockstep frame (host = pad 1 = Sonic, guest = pad 2 = Tails,
// the zone menus take both). It lives until the match ends (Release), not when the menus are left.
void VersusNet_Adopt(NetPlay *net);
void VersusNet_Release(void);
bool VersusNet_Active(void);
