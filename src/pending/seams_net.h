#pragma once

// Not game functions: the forwarding seams of the network pass (wave 16a;
// AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose whole
// body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless a
// test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

namespace Seam {

// Wave 16b closed both of wave 16a: 0x663D60 (OwnerTalkClass::GetChannel,
// session/ownertalkclass.h; IPXConnClass::Send_To 0x53F650 and
// IPXGlobalConnClass::Send_To 0x5403F0 call it) and 0x64DE80
// (Game::Add_CRC, session/framecrc.h; WinsockInterfaceClass's
// Build_Packet_CRC 0x7B1FD0 and Passes_CRC_Check 0x7B2050 call it). No
// forwarder is open here.

} // namespace Seam
