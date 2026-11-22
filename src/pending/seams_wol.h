#pragma once

#include "core/basicstructures.h"

#include <cstdint>

// Not game functions: the forwarding seams of the Westwood Online pass
// (wave 21w; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...)
// whose whole body is Pending::Call<R>(0xADDRESS, args...): the call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder becomes the real call.
class SessionClass;
class Wstring;
class WideWstring;

namespace Seam {

// (?) NetShare's message box (0x5E2CD0, 364 bytes, a __fastcall: `text`
// in ECX, `kind` in EDX): the template opened with `text` in its control
// 0x5B0 and run modally (0x7759E0) with `service` called while it waits;
// its answer. WOL::Start_Game_Now calls it with kind 0 and the online
// pump's thunk (0x77D710). Not a seam any more: the wave 22a lobby pass
// converted it (NetShare::Message_Box, lobby/lobby.h), which this
// forwards to. Named by behavior.
int NetShare_Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag);

// (?) The host's map preview downloaded (0x5E7920, 707 bytes).
// WOL::Check_Preview_Mode calls it. Not a seam any more: the wave 22a
// lobby pass converted it (NetShare::Download_Preview), which this
// forwards to. Named by behavior.
void NetShare_Download_Preview();

// (?) A narrow string made from the wide text of `wide` packed into 7-bit
// characters (0x7B82E0, a __fastcall: the result object in ECX, `wide`
// in EDX; the packing is 0x4335E0's, into (length + 1) * 16 / 7 bytes).
// WOL::Options_Text and NetShare::LAN_Options_Text send the map's
// description through it. Not a seam any more: the wave 22a foundation
// converted it (Wstring::PackedFromWide), which this forwards to. Named by
// behavior.
Wstring Wstring_From_Wide_Packed(WideWstring const * wide);

// (?) The machine's rating (0x5355D0: the processor and memory profile,
// "Profile: CPU ...", worked out once and kept in 0x825C8C).
// WOL::Request_Match (0x7A0690) sends it as RAT=. Not a seam any more:
// the wave 23a foundation converted it (Game::Machine_Rating, game/init.h),
// which this forwards to. Named by behavior.
int Machine_Rating();

// (?) The random map made for a tour match (0x595FB0, 848 bytes, not
// converted: the map seed's settings, the cached map of their hash in
// rmcache\ or a new one generated, `service` kept as the generator's idle
// call; a __fastcall, `dialog` in ECX, `service` in EDX).
// WOL::Setup_Tour_Match (0x7A2330) calls it with the match wait dialog
// and the online pump's thunk (0x77D710). Wave 23w (fork A). Named by
// behavior.
void Generate_Random_Map(void * dialog, bool (*service)());

// (?) The guest's game setup dialog's procedure (0x791B10, a __stdcall
// DLGPROC outside the ledger, not converted). The chat sink's
// OnChannelJoin (0x7A5890) opens the dialog 0xC9 with it. Wave 23w (fork
// A). Named by behavior.
std::intptr_t Guest_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The page shown in the external HTML viewer (0x551630, 363 bytes,
// not converted: a temporary .html file in the Windows directory holding
// "<title>ViewHTML</title>", its program found (FindExecutableA) and
// started with `url` (CreateProcessA); true when it started. A
// __fastcall, `url` in ECX). WebBrowser::Show_Topic (0x773600) calls it
// when there is no embedded browser component. Wave 23w (fork D). Named
// by behavior.
bool View_Html_External(char const * url);

// (?) The game creation dialog's procedure (0x78DB70, 1,114 bytes, not
// converted: the dialog 0xC3, its CreateGameDialogControl's text and
// option bytes and GameMaxPlayers set). WOL::Create_Game (0x789B60) runs
// it. Wave 23w (fork C2). Named by behavior.
std::intptr_t Create_Game_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The host's game setup dialog's procedure (0x78F7F0, a __stdcall
// DLGPROC outside the ledger, not converted). WOL::Create_Game (0x789B60)
// opens the dialog 0xC2 with it. Wave 23w (fork C2). Named by behavior.
std::intptr_t Host_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The chat object's event sink made as WOL::Create_Objects (0x785370)
// makes it: operator new of 0x20 bytes, CChatEventSink's constructor
// (0x7A41A0), the CComObject vtable 0x7F76B4 and SinkModuleLocks one
// more; its IChatEvent interface (offset 0). A seam because fork A's
// WOL::ChatEventSinkObject still has unconverted event slots (OnServerList,
// OnConnection, OnChannelList ...: the class is abstract). MERGE: becomes
// `new WOL::ChatEventSinkObject()` once they are converted. The seam's
// address is the inline construction site in 0x785370 (the operator new
// at 0x7853FA), not a ledger function: the constructor 0x7A41A0 itself is
// converted (wave 20a), and the ledger refuses an address that is both.
// Wave 23w (fork C1). Named by behavior.
void * New_Chat_Event_Sink();

// (?) The same for the net-util object's sink (CNetUtilEventSink's
// constructor 0x7A2FC0, vtable 0x7F766C; OnPing, OnLadderList, OnNewNick
// and OnWDTState not converted). MERGE: `new WOL::NetUtilEventSinkObject()`.
// Its address is the inline site in 0x785370 (the operator new at
// 0x7854D8), as for the chat sink. Wave 23w (fork C1). Named by behavior.
void * New_NetUtil_Event_Sink();

} // namespace Seam
