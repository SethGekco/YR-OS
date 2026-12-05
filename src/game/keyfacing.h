#pragma once

// (?) The facing a direction key stands for, the key's shift, ctrl and alt
// bits (0x100, 0x200, 0x400) cleared first: Up (0x26) 0, north; PgUp (0x21)
// 1; Right (0x27) 2; PgDn (0x22) 3; Down (0x28) 4; End (0x23) 5; Left
// (0x25) 6; Home (0x24) 7; -1 for any other key. A __fastcall (the key in
// ECX). No caller in the executable (laid out after Theater::FindIndex).
// Named by behavior.
int Key_To_Facing(unsigned key);
