#pragma once

// Not game functions: the middle range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimClass;
class BaseClass;
class BuildingClass;
class CaptureManagerClass;
class CellClass;
class FacingClass;
class FootClass;
class HouseClass;
class InfantryClass;
class DisplayClass;
class MapClass;
class ObjectClass;
class RadarClass;
class RulesClass;
class SlaveManagerClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
class CCFileClass;
class CCINIClass;
class FileClass;
class VoxLib;
namespace NetShare {
struct ListCell;
}
struct StorageClass;

namespace Seam {

// Wave 14b closed the last five of the earlier waves (0x481A00 CellClass::
// CollectCrate, 0x4265B0 ::Direction_Between, 0x6B0880 SlaveManagerClass::
// IsHomeCell, 0x772A50 ArmorType_FindIndex and 0x755CD0 VoxLib::VoxLib;
// their callers call the functions directly). The includes above stay:
// files of other ranges include this header.

// Wave 16a closed the eight of wave 15b: the movie players' subtitles
// (0x6C99D0 MovieSubtitles::Load, 0x6C9AE0 Free, 0x6C9C60 Update, 0x6C9D20
// Rewind, 0x6C9D30 SetCallback) and the DirectSound primary buffer around a
// movie (0x40A7A0 Audio::DirectSound, 0x40A7C0 SetPrimaryFormat, 0x40A850
// RestorePrimaryFormat), converted by the media pass; the players call
// them directly. No forwarder is open here.

// Wave 17a closed three of wave 16b: 0x4125F0 and 0x412600 (audio/
// vqasound.h, VQA::Open and VQA::Close call them) and the clock 0x4E24A0
// (runtime/tickclock.h, TickClock::Ticks); and the seven of the house's
// base plan and counters (BaseClass 0x42F070, 0x42EE30, 0x42F1E0,
// 0x42EBE0 and CounterClass 0x49FB70, 0x49FBE0, 0x49F9B0: HouseClass's
// save, load, loading constructor and INI reader call the members).

// Wave 17b closed the two of wave 16b that VQAClass gives the library,
// converted by the lower range in the same wave: the sound clock 0x4116A0
// and the sound handler 0x411820 (audio/vqasound.h, VQASound::Clock and
// VQASound::Handler; VQAClass::VQAClass hands them over directly).

// Wave 17b:
//
// (Two were closed in the same wave, converted by the lower range: 0x4741F0
// CCINIClass::ReadCCFile, ini/ccinifile.cpp, which Game::Init_Campaigns
// calls; and 0x4ACBC0 DisplayClass::GrowFog, display/displayshroud.cpp,
// which LogicClass::Update calls.)

// (0x6A5030 SidebarClass::Init_Clear was a forwarder here; converted in
// wave 18g by the interface pass, sidebar/sidebarart.cpp; MapClass::
// MouseInitClear calls it on the sidebar layer, ScrollClass::Instance.)

// (0x69E210 was a forwarder here; converted in wave 18a by the
// foundation pass: SHPReference::Clear_All, graphics/shpstruct.cpp.)

// (0x722C40 and 0x7221B0 were forwarders here; converted in wave 18a by
// the world pass: TiberiumClass::Growth_All and Spread_All, types/
// tiberiumclass.cpp; LogicClass::Update calls them.)

// (0x647040 was a forwarder here; converted in wave 18a by the
// foundation pass: EventClass::Queue_Options.)

// (0x6ABC40 TabClass::Special_Dialog was a forwarder here; converted in
// wave 18a by the interface pass, sidebar/tabclass.cpp; Game::
// KeyboardProcess calls it for Tab on TabClass::Instance.)

// Game::Prepare_Side_Mixfiles (0x534FA0) calls these once the side's
// archives are open. (0x72F350 OwnerDraw::Load_Side_Art and 0x72F440
// OwnerDraw::Set_Side_Color were forwarders here; converted in wave 18a,
// ui/ownerdrawside.cpp.)
// (0x674650 RulesClass::Read_AdvancedCommandBar was a forwarder here;
// converted in wave 18a, rules/rulessections.cpp; Game::
// Prepare_Side_Mixfiles calls it.)
// (0x6D02B0 TabClass::Load_Command_Bar was a forwarder here; converted
// in wave 18g, sidebar/tabclass.cpp; Game::Prepare_Side_Mixfiles calls it
// on TabClass::Instance.)

// (0x6A5000 SidebarClass::One_Time, reached through TabClass's jump
// 0x6D0260, and 0x6922E0 ScrollClass::Update were forwarders here;
// converted in wave 18g, sidebar/sidebarart.cpp and sidebar/
// scrollclass.cpp; MapClass::MouseOneTime and MouseUpdate call them on
// TabClass::Instance and ScrollClass::Instance.)

// (0x658640 RadarClass::Refresh_Diplomacy_Dialog was a forwarder here,
// opened in wave 18b; converted in the same wave by the upper range,
// radar/radarpanels.cpp; HouseClass::AcceptDefeat calls it on
// RadarClass::Instance. No forwarder is open here.)

// (Wave 19b opened five for the selection commands of UICmnds.cpp:
// 0x732280 Game::CombatantSelect, 0x733380 Game::HealthNav, 0x7336C0
// Game::VeterancyNav, 0x732CA0 Game::BeginTypeSelect and 0x732CC0
// Game::EndTypeSelect; converted in wave 20a, game/typeselecting.cpp; the
// keyboard commands of command/commandkeys.cpp call them directly. No
// forwarder is open here.)

// (Wave 20b's file sender, 0x694760 Send_Remote_File, was closed in wave
// 21b: session/sendfile.cpp.)

// Wave 21b (middle range): the lobby's player list.
// (The list cell's constructor 0x600630 was closed in wave 21b:
// OwnerDraw::Construct_List_Cell in ui/ownerdraw.h.)
// (?) The value an owner-drawn dialog `window` was pushed with (the
// element of OwnerDraw's dialog dictionary (0xAC1B00) keyed by the window,
// its +0x6C), 0 for a window it does not hold: OwnerDraw::GetDialogID
// (0x60D320, real since wave 22a). Caller: NetShare::Refresh_Player_List
// (0x5DAFE0).
int OwnerDraw_Dialog_Value(void * window);
// (?) The internet game's accept request: unless this computer's player
// accepted (0x77EBA0), the top dialog's start button (0x59F) sent 0x4DC
// with 1 and GUI text 0x7212 of wonline.cpp printed: WOL::Ask_Guest_To_
// Accept (0x7A2750, real since wave 22w; a forwarder now, kept because
// the lobby's file calls it). Caller: NetShare::Request_Accept (0x5E36E0).
void WOL_Ask_Guest_To_Accept();

} // namespace Seam
