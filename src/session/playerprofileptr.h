#pragma once

#include "session/playerprofile.h"
#include "wol/wdt.h"

// rc_ptr<PlayerProfile>'s destructor (vtable 0x7F3F44): the vtable store,
// then RefCountPtr's (0x65D460: the profile's reference released). The
// executable has only its deleting form (slot 0); the profile holders the
// converted code keeps (HeldProfile, the WOL code's locals) are
// RefCountPtrs, so nothing here reaches it yet.
template<>
rc_ptr<PlayerProfile>::~rc_ptr();
