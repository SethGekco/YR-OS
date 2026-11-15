#pragma once

// Not game functions: the forwarding seams of the network pass (waves 16a
// and 17a; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose
// whole body is Pending::Call<R>(0xADDRESS, args...): the call aborts
// unless a test installed a handler of that exact signature. When the
// owner converts the function, the forwarder becomes the real call.

class CCINIClass;
class DisplayClass;
class FileClass;
class LogicClass;
class MapClass;
struct ModemRegistryEntry;

namespace Seam {

// Wave 16b closed both of wave 16a: 0x663D60 (OwnerTalkClass::GetChannel,
// session/ownertalkclass.h; IPXConnClass::Send_To 0x53F650 and
// IPXGlobalConnClass::Send_To 0x5403F0 call it) and 0x64DE80
// (Game::Add_CRC, session/framecrc.h; WinsockInterfaceClass's
// Build_Packet_CRC 0x7B1FD0 and Passes_CRC_Check 0x7B2050 call it).

// Wave 17a: the main loop's callees of other classes (game/mainloop.cpp).
// Wave 17b closed four of them, converted by their owners: 0x4A9840
// (DisplayClass::ScrollMap), 0x4F4320 (DisplayClass::GetInputAndUpdate),
// 0x4D2370 (FoggedObjectClass::MarkFoggedCells) and 0x637270
// (Planning::Update); Game::MainLoop and Game::Frame_Wait call them. And
// 0x55AFB0 LogicClass::Update, converted in wave 17b.

// (0x637550 was a seam here; converted in wave 18a by the foundation
// pass: Planning::Queue_Taken_Packets, planning/planninghelpers.cpp.)

// (0x725C70 AbstractClass::RemoveAllInactive was a seam here; converted
// in wave 17a by the foundation pass, abstract/abstractremove.cpp;
// Game::MainLoop calls it.)

// (0x643C50 ProgressScreenClass::SetPlayerProgress was a seam here;
// converted in wave 17b by the upper range, ui/progressdraw.cpp;
// SessionClass::SetProgress calls it.)

// (0x474430 CCINIClass::WriteCCFile was a pass-through forwarder here;
// closed in wave 18a: SessionClass::Write_Settings and
// Write_Chat_Settings call it directly.)

// Wave 17a, step 3: the serial manager's callees of other classes
// (ipx/nullmodemclass.cpp).

// (0x4A50A0 Delay_Ticks was a seam here; converted in wave 17b by the
// lower range, runtime/timer.cpp; NullModemClass::Hangup_Modem calls it.)

// (?) The modem description `index` (0 to 9) read from the registry into
// `self` (0x5BB6E0, thiscall; handler signature void(ModemRegistryEntry *,
// int)); the block itself is operator new, and it is unmade by `delete`
// (its destructor 0x5BBEE0 was a seam here too, converted in wave 17b:
// ipx/nullmodemclass.cpp). NullModemClass::Find_Modem_Port (Init 0x5F16E0,
// Detect_Port 0x5F19E0).
void ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index);

} // namespace Seam
