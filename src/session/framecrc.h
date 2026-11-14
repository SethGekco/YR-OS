#pragma once

namespace Game {

// (?) One step of the game's running checksums (the network packets' CRC
// of WinsockInterfaceClass, the frame checks around 0x64D000): `*crc`
// rotated left by one bit, plus `value`. A __fastcall (`crc` in ECX,
// `value` in EDX). Named after the network pass's forwarder
// (Seam::Add_CRC, which calls it until it is closed).
void Add_CRC(unsigned * crc, int value);

} // namespace Game
