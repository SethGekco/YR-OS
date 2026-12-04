#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AnimClass;
class HouseClass;
struct IStream;

// The lightning storm superweapon's running state (YRpp SuperClass.h,
// class LightningStorm): a set of globals and the static functions on
// them. Only the fields the converted functions touch are declared.
class LightningStorm
{
public:
	static bool Active;      // 0xA9FAB4  a storm is under way
	static int Deferment;    // 0xA9FAB8  frames until a requested storm starts
	static bool TimeToEnd;   // 0xA9FAD0  the storm has been asked to stop
	static CellStruct Coords;  // 0xA9F9CC  the storm's centre cell
	static HouseClass * Owner; // 0xA9FACC  the house that called it (null for a map action)
	static int Duration;       // 0x827FC4  frames the storm lasts (-1 at startup)
	static int StartTime;      // 0x827FC0  the frame it began (-1 at startup)

	// The cloud animations: those still forming, and all present.
	static DynamicVectorClass<AnimClass const *> & CloudsManifesting; // 0xA9FA60
	static DynamicVectorClass<AnimClass const *> & CloudsPresent;     // 0xA9F9D0
	// The bolts still in the first half of their animation.
	static DynamicVectorClass<AnimClass const *> & BoltsPresent;      // 0xA9FA18

	// Asks a running storm to stop (nothing when none runs).
	static void RequestStop();

	// (?) The weather superweapons' state cleared for a new scenario: both
	// cells (the storm's and the psychic dominator's) the zero cell, no
	// storm, no owners, no deferment, the nuke flash and the dominator
	// idle with their times at -1, the three animation lists emptied (their
	// storage freed), the scenario's AmbientTarget back to its
	// AmbientOriginal, the chronosphere's snapshot deleted and its effect
	// stopped, then RecalcLighting(-1, -1, -1, false). TimeToEnd is not
	// touched. Named by behavior; ScenarioClass::Clear_Scenario calls it.
	static void Clear();

	// A storm is running or one is pending.
	static bool HasDeferment();

	// (?) Active; a tiny getter the executable reaches through 15 callers.
	// Named by behavior.
	static bool IsActive();

	// (?) Sets Active (a __fastcall with the flag in CL). Named by
	// behavior.
	static void Set_Active(bool active);

	// (?) Ends a running storm at once (nothing when none runs): Active
	// off, no owner, the storm's cell the zero cell (read at run time from
	// 0xA9F9F8), then the light (ScenarioClass::UpdateLighting, a tail
	// jump). Deferment, TimeToEnd and the animation lists are not touched.
	// Named by behavior.
	static void Stop_Now();

	// Starts a storm of `duration` frames centred on `cell` for `owner`.
	// The zero cell picks a random legal cell. Coords and Owner are taken
	// even when a storm runs already (and nothing else happens then). A
	// non-zero `deferment` only books the storm: the smaller deferment is
	// kept. Otherwise the storm starts now: a radar event, the radar
	// outage for every live house not allied with the owner (unless
	// MuteSWLaunches), the light, and with LightningPrintText the storm
	// sound and the "TXT_LIGHTNING_STORM" line.
	static void Start(int duration, int deferment, CellStruct cell, HouseClass * owner);

	// A cloud forms over `cell`: one of the rules' WeatherConClouds
	// (randomly) at the cell's centre, as high above the ground as half a
	// bolt picture is tall (plus a bridge's height on a bridge cell). The
	// cloud joins CloudsManifesting and CloudsPresent.
	static void Strike(CellStruct cell);

	// A bolt hits under `coords` (a forming cloud's position): a random
	// WeatherConBolts animation at the cell's centre on the ground (listed
	// in BoltsPresent), a random LightningSounds sound, the damage
	// animation of LightningDamage points of LightningWarhead for the
	// cell's land, the flash and the blast (DamageArea for the storm's
	// owner). Unless an infantryman stood in the cell, a strike that
	// changed the building, the nearest techno or the level of the cell,
	// or one on bare road, rock, wall or weeds, throws 2 to 4 random
	// MetallicDebris animations.
	static void Strike2(CoordStruct coords);

	// One logic frame of the weather effects: the nuke flash's fades end
	// on their timers, the dominator and the chronosphere effect step,
	// bolts past half their animation leave BoltsPresent, forming clouds
	// past half theirs strike (Strike2) and leave CloudsManifesting, and
	// clouds on their last frame leave CloudsPresent. With no cloud left a
	// storm asked to end is over. A running storm ends after Duration
	// frames, strikes its centre every LightningHitDelay frames and every
	// LightningScatterDelay frames one cell up to LightningCellSpread / 2
	// away in each direction (three tries for a legal cell at least
	// LightningSeparation cells from every cloud). A booked storm counts
	// its deferment down, starts at 0 and, with LightningPrintText, warns
	// every 225 frames.
	static void Update();

	// (YRpp's name) Relights the scenario and has the player's radar
	// checked again.
	static void Init();

	// The "Msg:LightningStormActive" line in the player's colour.
	static void PrintMessage();

	// (?) The weather superweapons' state into a saved game (a static with
	// the stream in ECX), each write checked, the first failure ending it
	// (nothing is answered): Active (1 byte), StartTime, Duration,
	// Deferment, TimeToEnd (1 byte), NukeFlash::StartTime and Duration,
	// NukeFlash::Status, PsyDom::Status, PsyDom::Anim, Coords,
	// PsyDom::Coords (a cell each), Owner, PsyDom::Owner (the pointers as
	// ids), then CloudsManifesting, CloudsPresent and BoltsPresent (each
	// its count and its entries' ids). Named by behavior; the saved game's
	// globals writer (Game::Save_Globals) calls it.
	static void Save(IStream * stream);

	// (?) Its partner (a static with the stream in ECX; the saved game's
	// globals reader, Game::Load_Globals, calls it and drops the answer):
	// the same values read back in the same order, each read checked and
	// the first failure answered at once (the values read so far kept).
	// PsyDom::Anim, Owner and PsyDom::Owner go to the swizzle manager as
	// they are read. Each animation list gets its count and its entries
	// appended (AddItem; the list is not emptied first), then the swizzle
	// manager is handed entries 0 to the count read (quirk kept: the first
	// entries of the list, not the ones appended, when it held some). At
	// the end ChronoScreenEffect::Snapshot is forgotten (set to null, not
	// freed). The last read's HRESULT otherwise. Named by behavior.
	static long Load(IStream * stream);
};
