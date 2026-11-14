#pragma once

// Not game functions: the forwarding seams of the network pass (wave 16a;
// AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose whole
// body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless a
// test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

namespace Seam {

// 0x663D60, a member of the object at 0xB052D0 (a vector of the Internet
// game's peer records: the record's first byte an id, its byte +0x28 a
// channel; the class is not named and not converted, outside the network
// pass's ranges): the channel byte of the record whose id is `id`; -1
// (0xFF) for none, for a zero channel and for `id` -1. The object is
// implied (the forwarder passes none). Called by IPXConnClass::Send_To
// (0x53F650) and IPXGlobalConnClass::Send_To (0x5403F0).
char Peers_Channel(int id);

// 0x64DE80, the CRC step of the game's frame checks (next to
// Game::ComputeFrameCRC; not converted, the foundation pass's): `*crc`
// rotated left by one bit plus `value`, a __fastcall (`crc` in ECX,
// `value` in EDX). Called by WinsockInterfaceClass::Build_Packet_CRC
// (0x7B1FD0) and Passes_CRC_Check (0x7B2050).
void Add_CRC(unsigned * crc, int value);

} // namespace Seam
