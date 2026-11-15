#pragma once

#include "core/basicstructures.h"
#include "platform/windowops.h"

// Not game functions: the forwarding seams of the network pass (waves 16a
// and 17a; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...) whose
// whole body is Pending::Call<R>(0xADDRESS, args...): the call aborts
// unless a test installed a handler of that exact signature. When the
// owner converts the function, the forwarder becomes the real call.

class CCINIClass;
class HouseClass;
class DisplayClass;
class FileClass;
class IPXAddressClass;
class LogicClass;
struct GlobalPacketType;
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

// Wave 19a (network pass).

// (?) The sound serviced (0x406F70, the audio code's; handler signature
// void()): unless it runs already or the audio is not started, every 34
// milliseconds of the audio clock the mixer, the tracked sounds, the
// announcer, the music and the streams are serviced. Game::CallBack calls
// it first, every time, so tests that count the idle calls answer it.
void Audio_Service();

// (?) The finished object of `self`'s factory for the kind (0x4FB0E0,
// HouseClass, 1,426 bytes on the frontier; the kind, the heap index, the
// naval flag and the cell; handler signature bool(HouseClass *, int, int,
// bool, CellStruct const *)) placed at the cell: the Place event's work.
// EventClass::Execute calls it.
bool HouseClass_Place_Object(HouseClass * self, int kind, int heapID, bool naval, CellStruct const * cell);

// (?) `self` handed to the computer (0x50A5C0, HouseClass, 2,375 bytes on
// the frontier; handler signature void(HouseClass *)): a human house that
// lost its player becomes a computer one ("Computer", the rules' IQ, its
// objects' orders reset). SessionClass::Destroy_Null_Connection calls it.
void HouseClass_Become_Computer(HouseClass * self);

// (?) A line printed to the chat output (control 0x53F: the lobby's, host's
// and guest's "EditOutput") of the topmost dialog that has one, the dialog
// stack walked down (0x5E2700, 135 bytes, the network dialogs' code; cdecl
// with the arguments behind the format; handler signature void(int,
// WideChar const *, WideChar const *, WideChar const *)): `format` and the
// arguments behind it through vswprintf into 1,024 characters, added in
// colour `color` (0x5E2820). The callers pass at most two texts behind
// the format; the ones they do not pass are null here. WOL::
// Online_Command and WOL::Reply_Command call it with colour -1 (0x7EEF28)
// and a text that is used as the format (quirk kept), none behind it;
// CampaignScoreClass::Show (0x46FC00) with colour -1, GUI:PlayerLeftCoop
// and the leaving player's name, and with a chat packet's colour,
// "[%s] %s" (0x81B460), the sender's name and the message;
// NetShare::Ask_Guest_To_Accept (0x5E2340) with colour -1 and
// GUI:HostGameStartJoiner as the format.
void Print_To_Chat_Output(int color, WideChar const * format, WideChar const * first = nullptr,
	WideChar const * second = nullptr);

// (?) As Print_To_Chat_Output, to control 0x5B5 (0x5E2790, 135 bytes;
// handler signature void(int, WideChar const *)). The same callers.
void Print_To_Chat_Output_5B5(int color, WideChar const * format);

// (?) The debug pages' window shown when the pages are to be (0x5BC3C0,
// 58 bytes, game/debugpages; handler signature void()): made first when
// there is none (0x5BC530), shown and given the focus.
// Game::Process_Network_Events calls it every 128 frames under
// Game::Network::DebugView.
void DebugPages_Show();

// (?) Debug page `index` (0x5BC450, 8 bytes, a __fastcall; handler
// signature void *(int)): the page's block from the table at 0xABF168.
// The same caller asks for page 4.
void * DebugPages_Page(int index);

// (?) A page's cursor set to column `x`, line `y` (0x5BCC40, 23 bytes,
// thiscall: +0x271C, +0x2720; handler signature void(void *, int, int)).
// The same caller: column 0, line 23.
void DebugPages_Set_Cursor(void * page, int x, int y);

// (?) A line printed on a page while the window is up (0x5BD1F0, 76
// bytes, cdecl with the arguments behind the format: vsprintf into 255
// characters, then 0x5BD0D0; handler signature void(void *, char const *,
// int, int)). The same caller prints "Processing Ticks:%03d
// Frames:%03d\n" with SessionClass::ProcessTicks and ProcessFrames.
void DebugPages_Print(void * page, char const * format, int first, int second);

// Wave 19a: the co-operative campaign's score screens' callees of other
// classes (coopcamp/campscore.cpp).

// No longer seams: the score screens' art, converted in wave 19a
// (foundation pass, ui/ownerdrawart.cpp); each forwards to the real
// function. OwnerDraw::LoadScoreArt (0x72D300): CampaignScoreClass::Show
// (0x46FC00) and CampaignEndScoreClass::Show (0x471420) call it with
// ScenarioClass::Instance->PlayerSideIndex; OwnerDraw::UnloadScoreArt
// (0x72D350): the same callers, after their dialogs; OwnerDraw::
// LoadEndScoreArt (0x72D730): CampaignEndScoreClass::Show, after
// OwnerDraw_Load_Score_Art; OwnerDraw::UnloadEndScoreArt (0x72D780): the
// same, before OwnerDraw_Unload_Score_Art.
void OwnerDraw_Load_Score_Art(int side);
void OwnerDraw_Unload_Score_Art();
void OwnerDraw_Load_End_Score_Art(int side);
void OwnerDraw_Unload_End_Score_Art();

// No longer a seam: UI::RunModalDialog (0x60D380), converted in wave 19a
// (foundation pass, ui/ui.cpp); this forwards to it.
// CampaignEndScoreClass::Show runs its dialog (0xBC7) with it, `flag`
// false.
int UI_Run_Modal_Dialog(char const * name, Platform::DialogProc proc, bool flag);

// (?) A global channel packet answered when it is a query of the
// network dialogs (0x5DFE00, 682 bytes, a __fastcall: the packet in ECX,
// its sender in EDX; handler signature bool(GlobalPacketType *,
// IPXAddressClass *)): true when it was such a packet (the queries of
// commands 0 and 2 answered to the sender) and the caller is to pass it
// over.
// CampaignScoreClass::Show (0x46FC00) asks it for every packet of
// product 0xAA04; Game::Service_Global_Channel (0x48D1E0) for every
// packet of that product whose command it does not handle itself.
bool NetShare_Answer_Query(GlobalPacketType * packet, IPXAddressClass * address);

} // namespace Seam
