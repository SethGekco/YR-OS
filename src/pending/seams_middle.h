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
class RulesClass;
class SlaveManagerClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
class CCFileClass;
class CCINIClass;
class FileClass;
class VoxLib;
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

// 0x6A5030 SidebarClass::Init_Clear() (?), the upper range's layer of the
// map object (thiscall on 0x87F7E8): the sidebar's strips emptied, then
// the layers below cleared in turn (the radar's 0x652DE0 and on down to
// the map's). MapClass::MouseInitClear (MouseClass::Init_Clear, 0x5BDF50)
// calls it first.
void SidebarClass_Init_Clear(MapClass * self);

// 0x69E210 (?), a __fastcall free function without arguments: every SHP
// reference that owns its loaded data (the list from 0xB077B0) has it
// unloaded and freed, then the scratch block at 0xB077B4 too. Named by
// behavior. Game::Clear_All_Objects (0x534450) calls it before the
// target index is emptied.
void SHPReference_Clear_All();

// 0x722C40 and 0x7221B0 (?), the upper range's TiberiumClass code, both
// __fastcall without arguments: with the scenario's TiberiumGrowthEnabled
// (+0x34A6) set, every tiberium type whose GrowthLogic timer (+0x11C;
// 0x722C40) or SpreadLogic timer (+0x100; 0x7221B0) ran out takes its
// step. Named by behavior. LogicClass::Update calls both every frame.
void TiberiumClass_Growth_All();
void TiberiumClass_Spread_All();

// 0x647040 (?), the upper range's event code, a __fastcall without
// arguments: unless the player's house (HouseClass::CurrentPlayer) has
// lost, been defeated or given up (+0x1F7, +0x1F8, +0x1F6), an event of
// type 0xC (EventClass::EventClass 0x4C66C0 with the house's array index)
// is appended to the out list when it has room; true then. Named by
// behavior. Game::KeyboardProcess (0x55DEE0) calls it for Escape.
bool EventClass_Queue_Options();

// 0x6ABC40 (?), the upper range's TabClass code (thiscall on the map
// object): in any game but a campaign (SessionClass::GameMode not 0) the
// special dialog (Game::SpecialDialog, 0xA8EDA0) becomes 8. Named by
// behavior. Game::KeyboardProcess calls it for Tab.
void TabClass_Special_Dialog(MapClass * self);

// Game::Prepare_Side_Mixfiles (0x534FA0) calls these four once the side's
// archives are open:
//
// 0x72F350 (?), the upper range's owner-draw code, a __fastcall without
// arguments: the owner-drawn dialogs' side art loaded again (0x730100,
// 0x730400, 0x730530, 0x72FA10, then the shapes through 0x72ADE0, the
// side's pair first by ScenarioClass PlayerSideIndex (+0x34B8), and
// 0x72FC60). Named by behavior.
void OwnerDraw_Load_Side_Art();
// 0x72F440 (?), the same code (`side` in ECX): the three bytes at 0xB0FA1C
// taken from the side's table (0: 0xB0F9D8, 1: 0xB0FB04, any other:
// 0xB0FAA0). Named by behavior.
void OwnerDraw_Set_Side_Color(int side);
// 0x674650 RulesClass::Read_AdvancedCommandBar(CCINIClass *, bool) (YRpp's
// name; the upper range's rules): the command bar's buttons read from
// [MultiplayerAdvancedCommandBar] when `multiplayer`, else
// [AdvancedCommandBar]. Called on RulesClass::Instance with
// CCINIClass::INI_UIMD; the answer is dropped.
bool RulesClass_Read_AdvancedCommandBar(RulesClass * self, CCINIClass * ini, bool multiplayer);
// 0x6D02B0 (?), the upper range's TabClass code (thiscall on the map
// object): the command bar's art (0x6A5840), the button shapes
// Button00.SHP .. Button24.SHP and the bar's measures, and +0x5520
// cleared. Named by behavior.
void TabClass_Load_Command_Bar(MapClass * self);

// The mouse layer of the map object (map/mapmouse.cpp) reaches the layers
// below it, the upper range's:
//
// 0x6A5000 (?), SidebarClass::One_Time (thiscall on the map object; the
// executable calls it through TabClass's 5-byte jump 0x6D0260): the radar's
// One_Time (0x652CF0), then the sidebar's art retrieved (four
// MixFileClass::Retrieve calls into 0xB07BC0 ...). MapClass::MouseOneTime
// (MouseClass::One_Time, 0x5BDF30) calls it first.
void SidebarClass_One_Time(MapClass * self);
// 0x6922E0 (?), ScrollClass::Update (thiscall on the map object): the
// scroll step (0x692F30), then the help layer's Update (0x6D0680) with
// `key` and `mouse`. MapClass::MouseUpdate (MouseClass::Update, 0x5BDDC0)
// calls it after the cursor's animation step. Handler signature
// void(MapClass *, int const *, Point2D const *).
void ScrollClass_Update(MapClass * self, int const & key, Point2D const & mouse);

} // namespace Seam
