#pragma once

#include "core/basicstructures.h"

namespace Game {

// (?) One step of the game's running checksums (the network packets' CRC
// of WinsockInterfaceClass, the frame checks around 0x64D000): `*crc`
// rotated left by one bit, plus `value`. A __fastcall (`crc` in ECX,
// `value` in EDX). Named after the network pass's forwarder
// (Seam::Add_CRC, which calls it until it is closed).
void Add_CRC(unsigned * crc, int value);

// (?) The CRC of a name: `text` copied (an 80-character buffer) and upper
// cased (_wcsupr, its ASCII fast path), then each character Add_CRC'd
// into 0. A thiscall (`text` in ECX). The chat line stamps its packets
// with Game::NetworkText's. Named by behavior.
unsigned Name_CRC(WideChar const * text);

// (?) The same for a narrow name (0x5DAB80, no caller reaches it): `text`
// (ECX) copied (strcpy into an 80-byte buffer), upper cased (_strupr, its
// ASCII fast path) and each byte, sign-extended (movsx), Add_CRC'd into
// 0; the length taken again (strlen) each round. A name of 80 bytes or
// more runs past the buffer in the executable (FIX NameCRCNarrowBound).
// Named by behavior.
unsigned Name_CRC(char const * text);

} // namespace Game
