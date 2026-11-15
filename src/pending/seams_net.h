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
class ProgressScreenClass;
struct ModemRegistryEntry;

namespace Seam {

// Wave 16b closed both of wave 16a: 0x663D60 (OwnerTalkClass::GetChannel,
// session/ownertalkclass.h; IPXConnClass::Send_To 0x53F650 and
// IPXGlobalConnClass::Send_To 0x5403F0 call it) and 0x64DE80
// (Game::Add_CRC, session/framecrc.h; WinsockInterfaceClass's
// Build_Packet_CRC 0x7B1FD0 and Passes_CRC_Check 0x7B2050 call it).

// Wave 17a: the main loop's callees of other classes (game/mainloop.cpp).

// YRpp DisplayClass::ScrollMap (slot 41), called directly on the map: the
// view moved one step in `direction` by `*distance` (a handler's
// signature: bool(DisplayClass *, int, int *, bool)). Game::MainLoop.
bool DisplayClass_ScrollMap(DisplayClass * self, int direction, int * distance, bool really);

// YRpp GScreenClass::GetInputAndUpdate (slot 9), called directly on the
// map: the key and the mouse position read, the screen updated with them
// (bool-less: void(MapClass *, unsigned *, int *, int *)). Game::MainLoop
// and Game::Frame_Wait.
void MapClass_GetInputAndUpdate(MapClass * self, unsigned * key, int * x, int * y);

// (?) A pass over the movers (the vector at 0x8B3D14) marking the cells
// they stand on (bit 0x400000 of the cell's +0x140). Game::MainLoop.
void Foot_Unknown4D2370();

// YRpp LogicClass::Update (on LogicClass::Instance). Game::MainLoop.
void LogicClass_Update(LogicClass * self);

// (?) The planning mode's two frame steps: the planned events of the
// vector at 0xAC4B48 deleted (0x637550; called twice a frame), and the
// planning paths' upkeep (0x637270, at the frame's end). Game::MainLoop.
void Planning_Unknown637550();
void Planning_Unknown637270();

// (0x725C70 AbstractClass::RemoveAllInactive was a seam here; converted
// in wave 17a by the foundation pass, abstract/abstractremove.cpp;
// Game::MainLoop calls it.)

// (?) The loading screen's share of player `player` set to `percent` of
// its whole (MainProgress x 0.01 x percent, no more than the whole) and,
// when it changed, the screen redrawn (0x643C50; handler signature
// void(ProgressScreenClass *, int, double, int, int)). SessionClass::
// SetProgress (session/sessionclass.cpp).
void ProgressScreenClass_SetPlayerProgress(ProgressScreenClass * self, int player, double percent, int a, int b);

// YRpp CCINIClass::WriteCCFile: the INI's text written to `file`
// (handler signature void(CCINIClass *, FileClass *, bool)).
// SessionClass::Write_Settings (session/sessionclass.cpp).
void CCINIClass_WriteCCFile(CCINIClass * self, FileClass * file, bool digest);

// Wave 17a, step 3: the serial manager's callees of other classes
// (ipx/nullmodemclass.cpp).

// (?) A busy wait of `ticks` system timer ticks (0x4A50A0; fastcall, the
// count in ECX; handler signature void(int)). NullModemClass::Hangup_Modem.
void Delay_Ticks(int ticks);

// (?) The modem description `index` (0 to 9) read from the registry into
// `self` (0x5BB6E0, thiscall; handler signature void(ModemRegistryEntry *,
// int)), and one unmade (0x5BBEE0 through its thunk 0x5BBED0; handler signature
// void(ModemRegistryEntry *)); the block itself is operator new / delete.
// NullModemClass::Find_Modem_Port (Init 0x5F16E0, Detect_Port 0x5F19E0).
void ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index);
void ModemRegistryEntry_Destruct(ModemRegistryEntry * self);

} // namespace Seam
