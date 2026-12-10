// VERIFIES 0x7207F0 (ThemeClass::Scan)
// VERIFIES 0x720EA0 (ThemeClass::Stop)
// VERIFIES 0x720F70 (ThemeClass::Suspend)
// VERIFIES 0x74E6B0 (VeinholeMonsterClass::RecalculateSpread)
// VERIFIES 0x66D150 (RulesClass::Read_ElevationModel)
// VERIFIES 0x66D1F0 (RulesClass::Read_WallModel)
// VERIFIES 0x672230 (RulesClass::Read_Maximums)
// VERIFIES 0x66D480 (RulesClass::Read_ColorAdd)
// VERIFIES 0x6727D0 (RulesClass::Read_SmudgeTypes)
// VERIFIES 0x674240 (RulesClass::Read_IQ)
// VERIFIES 0x6743D0 (RulesClass::Read_JumpjetControls)
// VERIFIES 0x66D270 (RulesClass::Read_Difficulty)
// VERIFIES 0x6296B0 (ParasiteClass::Save)
// VERIFIES 0x65B450 (RadSiteClass::Save)
// VERIFIES 0x71A700 (TemporalClass::Save)
// VERIFIES 0x71CF30 (TerrainClass::Save)
// VERIFIES 0x691690 (ScriptClass::Save)
// VERIFIES 0x691DE0 (ScriptTypeClass::Save)
// VERIFIES 0x6CDFD0 (SuperClass::Save)
// VERIFIES 0x6CE8D0 (SuperWeaponTypeClass::Save)
// VERIFIES 0x6E3E30 (TActionClass::Save)
// VERIFIES 0x71F930 (TEventClass::Save)
// VERIFIES 0x6E57A0 (TagClass::Save)
// VERIFIES 0x6E6470 (TagTypeClass::Save)
// VERIFIES 0x6E8680 (TaskForceClass::Save)
// VERIFIES 0x6EC540 (TeamClass::Save)
// VERIFIES 0x6F1B90 (TeamTypeClass::Save)
// VERIFIES 0x7268D0 (TriggerClass::Save)
// VERIFIES 0x727C80 (TriggerTypeClass::Save)
// VERIFIES 0x62D810 (ParticleClass::Save)
// VERIFIES 0x7BBAF0 (XSurface::CopyFromWhole)
// VERIFIES 0x7BB340 (XSurface::FillRectTrans)
// VERIFIES 0x7BAB50 (XSurface::DrawLineColor_AZ)
// VERIFIES 0x7BAB60 (XSurface::DrawMultiplyingLine_AZ)
// VERIFIES 0x7BAB70 (XSurface::DrawSubtractiveLine_AZ)
// VERIFIES 0x7BAB80 (XSurface::DrawRGBMultiplyingLine_AZ)
// VERIFIES 0x7BAB30 (XSurface::DrawDashedLine_)
// VERIFIES 0x7BAB40 (XSurface::DrawLine_)
// VERIFIES 0x7BAEB0 (XSurface::SetPixel)
// VERIFIES 0x7BAE60 (XSurface::GetPixel)
// VERIFIES 0x7BADC0 (XSurface::DrawRectEx)
// VERIFIES 0x7BAD90 (XSurface::DrawRect)
// VERIFIES 0x748170 (UnitTypeClass::WhatAmI)
// VERIFIES 0x747560 (UnitTypeClass::CreateObject)
// VERIFIES 0x691E00 (ScriptTypeClass::ComputeCRC)
// VERIFIES 0x6E63E0 (TagTypeClass::ComputeCRC)
// VERIFIES 0x6E8750 (TaskForceClass::ComputeCRC)
// VERIFIES 0x6B1390 (SlaveManagerClass deleting destructor)
// VERIFIES 0x6B8140 (SpawnManagerClass deleting destructor)
// Expected values by hand from the pseudocode and the disassembly. The
// theme scan reads a small WAV file the test writes into its working
// directory and removes again (22,050 Hz, one channel, 16 bits: 44,100
// bytes a second, so a data chunk of 132,300 bytes is 3 seconds). Not
// pinned: the stream branches of ThemeClass::Stop and Suspend (the player
// has no stream here).
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "audio/audiocontroller.h"
#include "ini/cciniclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particleclass.h"
#include "platform/com.h"
#include "radsite/radsiteclass.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "runtime/priorityqueue.h"
#include "runtime/straw.h"
#include "smudge/smudgetypeclass.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "target/targetindex.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "terrain/veinholemonsterclass.h"
#include "terraintype/terraintypeclass.h"
#include "theme/themeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "housetype/housetypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace
{

class TextStraw : public Straw
{
public:
	explicit TextStraw(std::string text) : Text(std::move(text)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

// A stream that counts what it is given and answers `Answer`.
struct CountingStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 0; }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		Bytes += count;
		if (written != nullptr) {
			*written = count;
		}
		return Answer;
	}
	unsigned long Bytes = 0;
	long Answer = 0;
};

long const Failure = static_cast<long>(static_cast<int>(0x80004005u));

// The three answers of a Save: all is well (0), a success that is not
// S_OK (1) and a failure. `zeroed` classes turn every success into 0.
template<class T>
void CheckSave(char const * name, T & object, bool zeroed)
{
	char what[128];
	CountingStream stream;
	std::snprintf(what, sizeof what, "%s::Save: S_OK and the id plus Size() bytes", name);
	Check(what, static_cast<int>(object.Save(&stream, 0)) == 0
		&& stream.Bytes == 4u + static_cast<unsigned>(object.Size()));
	stream.Answer = 1;
	std::snprintf(what, sizeof what, "%s::Save: a success other than S_OK", name);
	Check(what, static_cast<int>(object.Save(&stream, 0)) == (zeroed ? 0 : 1));
	stream.Answer = Failure;
	std::snprintf(what, sizeof what, "%s::Save: a failure is handed on", name);
	Check(what, static_cast<int>(object.Save(&stream, 0)) == static_cast<int>(Failure));
	std::snprintf(what, sizeof what, "%s::Save: no stream", name);
	Check(what, static_cast<int>(object.Save(nullptr, 0)) == static_cast<int>(0x80004003u));
}

struct Speck : ParticleClass
{
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	int vt_entry_1E8() override { return 0; }
};

void TestSaves()
{
	static ParasiteClass parasite;
	RadSiteClass radSite; // dies with the world there: its destructor clears its base cell's site
	static TemporalClass temporal;
	static ScriptClass script;
	static ScriptTypeClass scriptType;
	static SuperClass super;
	static SuperWeaponTypeClass superType;
	static TActionClass action;
	static TEventClass event;
	static TagClass tag;
	static TagTypeClass tagType;
	static TaskForceClass taskForce;
	static TeamClass team;
	static TeamTypeClass teamType;
	static TriggerClass trigger;
	static TriggerTypeClass triggerType;
	CheckSave("ParasiteClass", parasite, false);
	CheckSave("RadSiteClass", radSite, false);
	CheckSave("TemporalClass", temporal, false);
	{
		FakeTerrain terrain;
		CheckSave("TerrainClass", terrain, false);
	}
	CheckSave("ScriptClass", script, true);
	CheckSave("ScriptTypeClass", scriptType, true);
	CheckSave("SuperClass", super, true);
	CheckSave("SuperWeaponTypeClass", superType, true);
	CheckSave("TActionClass", action, true);
	CheckSave("TEventClass", event, true);
	CheckSave("TagClass", tag, true);
	CheckSave("TagTypeClass", tagType, true);
	CheckSave("TaskForceClass", taskForce, true);
	CheckSave("TeamClass", team, true);
	CheckSave("TeamTypeClass", teamType, true);
	CheckSave("TriggerClass", trigger, true);
	CheckSave("TriggerTypeClass", triggerType, true);
	{
		Speck speck;
		speck.unknown_130 = 0;
		CheckSave("ParticleClass", speck, false);
		speck.unknown_130 = 0;
		CountingStream stream;
		stream.Answer = Failure;
		speck.Save(&stream, 0);
		Check("ParticleClass::Save: the byte at +0x130 is set whatever the answer", speck.unknown_130 == 1);
	}

	// The three checksums: the base's words, then the class's own.
	{
		scriptType.ActionsCount = 7;
		CRCEngine own;
		scriptType.ComputeCRC(own);
		CRCEngine model;
		scriptType.AbstractTypeClass::ComputeCRC(model);
		model(7);
		Check("ScriptTypeClass::ComputeCRC: the base, then the action count", own() == model());
		scriptType.ActionsCount = 8;
		CRCEngine other;
		scriptType.ComputeCRC(other);
		Check("ScriptTypeClass::ComputeCRC: the count matters", other() != model());
		scriptType.ActionsCount = 0;
	}
	{
		tagType.Persistence = 2;
		CRCEngine own;
		tagType.ComputeCRC(own);
		CRCEngine model;
		tagType.AbstractTypeClass::ComputeCRC(model);
		model(2);
		Check("TagTypeClass::ComputeCRC: the base, then Persistence", own() == model());
		tagType.Persistence = 0;
	}
	{
		taskForce.Group = 3;
		taskForce.CountEntries = 5;
		CRCEngine own;
		taskForce.ComputeCRC(own);
		CRCEngine model;
		taskForce.AbstractTypeClass::ComputeCRC(model);
		model(3);
		model(5);
		Check("TaskForceClass::ComputeCRC: the base, Group, the entry count", own() == model());
		CRCEngine swapped;
		taskForce.AbstractTypeClass::ComputeCRC(swapped);
		swapped(5);
		swapped(3);
		Check("TaskForceClass::ComputeCRC: in that order", own() != swapped());
		taskForce.Group = -1;
		taskForce.CountEntries = 0;
	}

	// The managers' deleting destructors: the object leaves its list and
	// is freed.
	{
		int const slaves = SlaveManagerClass::Array.Count;
		SlaveManagerClass * const manager = new SlaveManagerClass;
		SlaveManagerClass::Array.AddItem(manager);
		delete manager;
		Check("SlaveManagerClass: deleted and off the list", SlaveManagerClass::Array.Count == slaves);
		int const spawns = SpawnManagerClass::Array.Count;
		SpawnManagerClass * const spawner = new SpawnManagerClass;
		SpawnManagerClass::Array.AddItem(spawner);
		delete spawner;
		Check("SpawnManagerClass: deleted and off the list", SpawnManagerClass::Array.Count == spawns);
	}

	// UnitTypeClass.
	{
		// UnitClass is concrete since wave 21a. The type needs an index so
		// the house can count the vehicle (HouseClass::AddTracking 0x4FF700).
		static UnitTypeClass unitType;
		static HouseTypeClass country; // the constructor reads the owner's country (VeteranUnits)
		static HouseClass house;
		house.Type = &country;
		unitType.ArrayIndex = 0;
		// The game registers its locomotor classes at start-up; the vehicle's
		// constructor makes the type's (Drive) and raises a COM error without
		// one, as the executable does (FIX UnitNewNoLocomotor).
		Platform_RegisterComClass(unitType.Locomotor, MakeStandInLocomotor);
		Check("UnitTypeClass::WhatAmI", unitType.WhatAmI() == AbstractType::UnitType);
		ObjectClass * const made = unitType.CreateObject(&house);
		Check("UnitTypeClass::CreateObject: a vehicle of the type for the house", GameNewWorks<UnitClass> && made != nullptr
			&& made->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(made)->Type == &unitType
			&& static_cast<UnitClass *>(made)->Owner == &house);
	}
}

// A memory surface that records the two slots the converted bodies call.
class Canvas : public BSurface
{
public:
	Canvas(int width, int height) : BSurface(width, height) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = *toRect;
		From = *fromRect;
		Source = source;
		Flag1 = unknown1;
		Flag2 = unknown2;
		return CopyAnswer;
	}
	bool DrawLineEx(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color) override
	{
		if (Lines < 4) {
			Clips[Lines] = *clip;
			Starts[Lines] = *start;
			Ends[Lines] = *end;
			Colors[Lines] = color;
		}
		++Lines;
		return false;
	}
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	bool Flag1 = false;
	bool Flag2 = false;
	bool CopyAnswer = true;
	int Lines = 0;
	RectangleStruct Clips[4]{};
	Point2D Starts[4]{};
	Point2D Ends[4]{};
	unsigned Colors[4]{};
};

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

bool Line(Canvas const & canvas, int index, int x1, int y1, int x2, int y2)
{
	return canvas.Starts[index].X == x1 && canvas.Starts[index].Y == y1 && canvas.Ends[index].X == x2
		&& canvas.Ends[index].Y == y2;
}

void TestSurface()
{
	Canvas canvas(8, 6);
	Canvas source(5, 4);

	// CopyFromWhole.
	Check("CopyFromWhole: CopyFromPart's answer", canvas.CopyFromWhole(&source, true, false));
	Check("CopyFromWhole: both whole rectangles at (0, 0), the flags handed on", canvas.Copies == 1
		&& Same(canvas.To, 0, 0, 8, 6) && Same(canvas.From, 0, 0, 5, 4) && canvas.Source == &source && canvas.Flag1 && !canvas.Flag2);
	canvas.CopyAnswer = false;
	Check("CopyFromWhole: a refusal is handed back", !canvas.CopyFromWhole(&source, false, true) && !canvas.Flag1 && canvas.Flag2);

	// The slots an XSurface does not do.
	Point2D const a{1, 1};
	Point2D const b{4, 3};
	RectangleStruct const whole{0, 0, 8, 6};
	ColorStruct const red{255, 0, 0};
	bool const pattern[2] = {true, false};
	Check("FillRectTrans: no", !canvas.FillRectTrans(&whole, &red, 50));
	Check("DrawLineColor_AZ: no", !canvas.DrawLineColor_AZ(&whole, &a, &b, 1, 2, 3, true));
	Check("DrawMultiplyingLine_AZ: no", !canvas.DrawMultiplyingLine_AZ(&whole, &a, &b, 1, 2, 3, true));
	Check("DrawSubtractiveLine_AZ: no", !canvas.DrawSubtractiveLine_AZ(&whole, &a, &b, &red, 1, 2, true, true, true, true, 1.0f));
	Check("DrawRGBMultiplyingLine_AZ: no", !canvas.DrawRGBMultiplyingLine_AZ(&whole, &a, &b, &red, 1.0f, 1, 2));
	Check("DrawDashedLine_: 0", canvas.DrawDashedLine_(&a, &b, 5, pattern, 0, true) == 0);
	Check("DrawLine_: no", !canvas.DrawLine_(&a, &b, 5, true));

	// SetPixel / GetPixel: a word on a two-byte surface.
	Point2D const at{3, 2};
	Check("SetPixel: true", canvas.SetPixel(&at, 0x1ABCD));
	unsigned short stored = 0;
	std::memcpy(&stored, static_cast<char const *>(canvas.Buffer.Block) + (2 * 8 + 3) * 2, 2);
	Check("SetPixel: the low word at row 2, column 3", stored == 0xABCD && canvas.LockLevel == 0);
	Check("GetPixel: the word back", canvas.GetPixel(&at) == 0xABCD && canvas.LockLevel == 0);
	// One byte a pixel.
	canvas.BytesPerPixel = 1;
	Point2D const corner{0, 0};
	canvas.SetPixel(&corner, 0x1234);
	Check("SetPixel: one byte on a one-byte surface", *static_cast<unsigned char const *>(canvas.Buffer.Block) == 0x34
		&& canvas.GetPixel(&corner) == 0x34);
	canvas.BytesPerPixel = 2;
	// A surface without pixels.
	XSurface bare(4, 4);
	Check("SetPixel / GetPixel: no pixels, no", !bare.SetPixel(&corner, 1) && bare.GetPixel(&corner) == 0);

	// DrawRectEx: top, left, right, bottom.
	RectangleStruct const clip{1, 1, 6, 4};
	RectangleStruct const rect{2, 1, 4, 3};
	Check("DrawRectEx: true", canvas.DrawRectEx(&clip, &rect, 0x55));
	Check("DrawRectEx: four lines with the clip and the colour", canvas.Lines == 4 && Same(canvas.Clips[0], 1, 1, 6, 4)
		&& Same(canvas.Clips[3], 1, 1, 6, 4) && canvas.Colors[0] == 0x55 && canvas.Colors[3] == 0x55);
	Check("DrawRectEx: top, left, right, bottom", canvas.Lines == 4 && Line(canvas, 0, 2, 1, 5, 1) && Line(canvas, 1, 2, 1, 2, 3)
		&& Line(canvas, 2, 5, 1, 5, 3) && Line(canvas, 3, 2, 3, 5, 3));
	// DrawRect: the same with the surface's rectangle as the clip.
	canvas.Lines = 0;
	Check("DrawRect: true", canvas.DrawRect(&rect, 0x66));
	Check("DrawRect: the surface's own rectangle clips", canvas.Lines == 4 && Same(canvas.Clips[0], 0, 0, 8, 6)
		&& canvas.Colors[2] == 0x66 && Line(canvas, 3, 2, 3, 5, 3));
}

void TestRules()
{
	static RulesClass rules;
	CCINIClass ini;
	TextStraw straw(
		"[ElevationModel]\r\n"
		"ElevationIncrement=4\r\n"
		"ElevationIncrementBonus=1.5\r\n"
		"[WallModel]\r\n"
		"AlliedWallTransparency=yes\r\n"
		"WallPenetratorThreshold=0.25\r\n"
		"[Maximums]\r\n"
		"Players=8\r\n"
		"[ColorAdd]\r\n"
		"First=10,20,30\r\n"
		"Second=1,2,3\r\n"
		"[SmudgeTypes]\r\n"
		"1=W10UCRATER\r\n"
		"2=W10UBURN\r\n"
		"[IQ]\r\n"
		"MaxIQLevels=5\r\n"
		"SuperWeapons=4\r\n"
		"Production=5\r\n"
		"GuardArea=2\r\n"
		"RepairSell=1\r\n"
		"AutoCrush=3\r\n"
		"Scatter=3\r\n"
		"ContentScan=3\r\n"
		"Aircraft=3\r\n"
		"Harvester=2\r\n"
		"SellBack=2\r\n"
		"[JumpjetControls]\r\n"
		"TurnRate=4\r\n"
		"Speed=14\r\n"
		"Climb=5.5\r\n"
		"CruiseHeight=500\r\n"
		"Acceleration=2.5\r\n"
		"WobblesPerSecond=0.15\r\n"
		"WobbleDeviation=40\r\n"
		"[Easy]\r\n"
		"FirePower=1.25\r\n"
		"Groundspeed=1.5\r\n"
		"Airspeed=1.75\r\n"
		"Armor=2.0\r\n"
		"ROF=0.5\r\n"
		"Cost=0.75\r\n"
		"BuildTime=1.5\r\n"
		"RepairDelay=0.5\r\n"
		"BuildDelay=0.25\r\n"
		"BuildSlowdown=yes\r\n"
		"DestroyWalls=no\r\n"
		"ContentScan=yes\r\n"
		"[Normal]\r\n"
		"FirePower=1.0\r\n"
		"[End]\r\n"
		"x=1\r\n");
	Check("the rules text loads", ini.Load(straw, false));
	CCINIClass empty;

	// [ElevationModel]: a missing key keeps the field.
	rules.ElevationIncrement = 9;
	rules.ElevationIncrementBonus = 9.0;
	rules.ElevationBonusCap = 2.5;
	Check("elevation: missing section", !rules.Read_ElevationModel(&empty) && rules.ElevationIncrement == 9);
	Check("elevation: read", rules.Read_ElevationModel(&ini) && rules.ElevationIncrement == 4
		&& rules.ElevationIncrementBonus == 1.5 && rules.ElevationBonusCap == 2.5);

	rules.AlliedWallTransparency = false;
	rules.WallPenetratorThreshold = 7.0;
	Check("wall: missing section", !rules.Read_WallModel(&empty) && rules.WallPenetratorThreshold == 7.0);
	Check("wall: read", rules.Read_WallModel(&ini) && rules.AlliedWallTransparency && rules.WallPenetratorThreshold == 0.25);

	rules.Players = 2;
	Check("maximums: true without the section, field kept", rules.Read_Maximums(&empty) && rules.Players == 2);
	Check("maximums: read", rules.Read_Maximums(&ini) && rules.Players == 8);

	Check("color add: missing section", !rules.Read_ColorAdd(&empty));
	rules.ColorAdd[2] = ColorStruct{9, 9, 9};
	Check("color add: read in file order", rules.Read_ColorAdd(&ini) && rules.ColorAdd[0].R == 10 && rules.ColorAdd[0].G == 20
		&& rules.ColorAdd[0].B == 30 && rules.ColorAdd[1].R == 1 && rules.ColorAdd[1].G == 2 && rules.ColorAdd[1].B == 3);
	Check("color add: entries without a key stay", rules.ColorAdd[2].R == 9);

	{
		int const before = SmudgeTypeClass::Array.Count;
		Check("smudge types: none in an empty file", !rules.Read_SmudgeTypes(&empty) && SmudgeTypeClass::Array.Count == before);
		RulesClass * const savedRules = RulesClass::Instance;
		RulesClass::Instance = &rules;
		Check("smudge types: true for a list", rules.Read_SmudgeTypes(&ini));
		Check("smudge types: each name is found or made", SmudgeTypeClass::Array.Count == before + 2);
		rules.Read_SmudgeTypes(&ini);
		Check("smudge types: a second reading makes none again", SmudgeTypeClass::Array.Count == before + 2);
		while (SmudgeTypeClass::Array.Count > before) {
			delete SmudgeTypeClass::Array.Items[SmudgeTypeClass::Array.Count - 1];
		}
		RulesClass::Instance = savedRules;
	}

	Check("IQ: missing section", !rules.Read_IQ(&empty));
	Check("IQ: read", rules.Read_IQ(&ini) && rules.MaxIQLevels == 5 && rules.IQSuperWeapons == 4 && rules.IQProduction == 5
		&& rules.IQGuardArea == 2 && rules.IQRepairSell == 1 && rules.AutoCrush == 3 && rules.IQScatter == 3
		&& rules.IQContentScan == 3 && rules.IQAircraft == 3 && rules.IQHarvester == 2 && rules.IQSellBack == 2);

	Check("jumpjet: missing section", !rules.Read_JumpjetControls(&empty));
	Check("jumpjet: read", rules.Read_JumpjetControls(&ini) && rules.TurnRate == 4 && rules.JumpjetSpeed == 14
		&& rules.JumpjetClimb == 5.5 && rules.JumpjetCruiseHeight == 500 && rules.JumpjetAcceleration == 2.5
		&& rules.JumpjetWobbleDeviation == 40);
	// INIClass::ReadDouble scans the text as a float: 0.15 arrives as the
	// float nearest to it.
	Check("jumpjet: a double is read with a float's precision",
		rules.JumpjetWobblesPerSecond == static_cast<double>(0.15f));

	DifficultyStruct easy{};
	easy.ArmorBias = 77.0;
	RulesClass::Read_Difficulty(&empty, &easy, "Easy");
	Check("difficulty: a missing section leaves the struct", easy.ArmorBias == 77.0);
	RulesClass::Read_Difficulty(&ini, &easy, "Easy");
	Check("difficulty: the biases", easy.FirepowerBias == 1.25 && easy.GroundspeedBias == 1.5 && easy.AirspeedBias == 1.75
		&& easy.ArmorBias == 2.0 && easy.ROFBias == 0.5 && easy.CostBias == 0.75 && easy.BuildTimeBias == 1.5);
	Check("difficulty: the delays and flags", easy.RepairDelay == 0.5 && easy.BuildDelay == 0.25 && easy.BuildSlowdown
		&& !easy.DestroyWalls && easy.ContentScan);
	DifficultyStruct normal{};
	RulesClass::Read_Difficulty(&ini, &normal, "Normal");
	Check("difficulty: the defaults", normal.FirepowerBias == 1.0 && normal.GroundspeedBias == 1.0 && normal.AirspeedBias == 1.0
		&& normal.ArmorBias == 1.0 && normal.ROFBias == 1.0 && normal.CostBias == 1.0 && normal.BuildTimeBias == 1.0
		&& normal.RepairDelay == 0.02 && normal.BuildDelay == 0.03 && !normal.BuildSlowdown && normal.DestroyWalls
		&& !normal.ContentScan);
}

void Put32(std::FILE * file, unsigned value)
{
	unsigned char const bytes[4] = {static_cast<unsigned char>(value), static_cast<unsigned char>(value >> 8),
		static_cast<unsigned char>(value >> 16), static_cast<unsigned char>(value >> 24)};
	std::fwrite(bytes, 1, 4, file);
}

void Put16(std::FILE * file, unsigned value)
{
	unsigned char const bytes[2] = {static_cast<unsigned char>(value), static_cast<unsigned char>(value >> 8)};
	std::fwrite(bytes, 1, 2, file);
}

void TestTheme()
{
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedOff = ThemeClass::MusicOff;
	AudioDeviceTag * const savedDevice = Audio::Device;
	static int device = 0;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);

	ThemeClass player{};
	player.CurrentTheme = 3;
	player.LastTheme = 5;
	player.QueuedTheme = 7;
	ThemeClass::MusicOff = true;
	player.Stop(false);
	player.Suspend();
	Check("stop / suspend: nothing while the music is off", player.CurrentTheme == 3 && player.LastTheme == 5
		&& player.QueuedTheme == 7);
	ThemeClass::MusicOff = false;
	ThemeClass::ScoresPresent = false;
	player.Stop(true);
	player.Suspend();
	Check("stop / suspend: nothing without music files", player.CurrentTheme == 3);
	ThemeClass::ScoresPresent = true;
	Audio::Device = nullptr;
	player.Stop(true);
	player.Suspend();
	Check("stop / suspend: nothing without a sound device", player.CurrentTheme == 3);
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);

	player.Suspend();
	Check("suspend: the last theme is queued, none plays", player.CurrentTheme == -1 && player.LastTheme == -1
		&& player.QueuedTheme == 5);
	player.Suspend();
	Check("suspend: nothing when none plays", player.QueuedTheme == 5);
	player.CurrentTheme = 3;
	player.LastTheme = 5;
	player.Stop(true);
	Check("stop: current, last and queued forgotten", player.CurrentTheme == -1 && player.LastTheme == -1
		&& player.QueuedTheme == -1 && !player.IsFading);
	player.LastTheme = 9;
	player.Stop(false);
	Check("stop: nothing when none plays", player.LastTheme == 9);

	// Scan.
	{
		std::FILE * const file = std::fopen("W10USONG.WAV", "wb");
		Check("the test's WAV file can be written", file != nullptr);
		if (file != nullptr) {
			std::fwrite("RIFF", 1, 4, file);
			Put32(file, 36 + 132300);
			std::fwrite("WAVE", 1, 4, file);
			std::fwrite("fmt ", 1, 4, file);
			Put32(file, 16);
			Put16(file, 1);      // PCM
			Put16(file, 1);      // one channel
			Put32(file, 22050);  // samples a second
			Put32(file, 44100);  // bytes a second
			Put16(file, 2);      // block align
			Put16(file, 16);     // bits a sample
			std::fwrite("data", 1, 4, file);
			Put32(file, 132300);
			unsigned char const silence[32] = {};
			std::fwrite(silence, 1, sizeof silence, file);
			std::fclose(file);
		}
		static ThemeControl there{};
		static ThemeControl missing{};
		std::strcpy(there.Sound, "W10USONG");
		std::strcpy(missing.Sound, "W10UNONE");
		there.Length = 99.0f;
		missing.Length = 99.0f;
		missing.Exists = true;
		ThemeControl * themes[2] = {&there, &missing};
		ThemeClass list{};
		list.Themes_Items = themes;
		list.Themes_Count = 2;
		ThemeClass::MusicOff = true;
		list.Scan();
		Check("scan: nothing while the music is off", !there.Exists && missing.Exists && there.Length == 99.0f);
		ThemeClass::MusicOff = false;
		list.Scan();
		Check("scan: a theme whose file is there, with its length in seconds", there.Exists && there.Length == 3.0f);
		Check("scan: a theme without a file keeps its length", !missing.Exists && missing.Length == 99.0f);
		std::remove("W10USONG.WAV");
	}

	Audio::Device = savedDevice;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedOff;
}

void TestSpread(World & world)
{
	static TerrainTypeClass holeType;
	holeType.Strength = 100;
	world.Rules.VeinholeTypeClass = &holeType;
	world.Rules.VeinholeGrowthRate = 50;
	world.Rules.MaxVeinholeGrowth = 16;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1; // any cell is eligible, no crater
	CellStruct const home{5, 5};
	VeinholeMonsterClass monster(&home);
	Unsorted::ScenarioInit = 0;
	Check("the monster has its growth data", monster.Queue != nullptr && monster.Nodes != nullptr
		&& monster.CellIndexesWithVeins != nullptr);

	auto Vein = [&](int x, int y, int stage, bool own) {
		world.At(x, y).OverlayTypeIndex = 0x7E;
		world.At(x, y).OverlayData = static_cast<unsigned char>(stage);
		monster.CellIndexesWithVeins[ToSurfaceIndex(CellStruct{static_cast<short>(x), static_cast<short>(y)})] = own ? 1 : 0;
	};
	Vein(6, 5, 0x30, true);  // distance 1
	Vein(5, 8, 0x40, true);  // distance 3
	Vein(7, 7, 0x30, true);  // sqrt(8): 2
	Vein(6, 6, 0x2F, true);  // not a full vein
	Vein(4, 5, 0x30, false); // another monster's
	world.At(5, 6).OverlayTypeIndex = 0x7D; // another overlay
	world.At(5, 6).OverlayData = 0x30;
	monster.CellIndexesWithVeins[ToSurfaceIndex(CellStruct{5, 6})] = 1;

	monster.NextFreeNodeIndex = 9;
	monster.VeinCount = 9;
	monster.RecalculateSpread();
	CheckIs("spread: three full veins of its own", monster.VeinCount, 3);
	CheckIs("spread: three nodes used", monster.NextFreeNodeIndex, 3);
	CheckIs("spread: three on the heap", monster.Queue->Count, 3);
	// Keys 999, 997 and 998: the farthest cell (the smallest key) on top.
	bool keys[3] = {false, false, false};
	bool cells = true;
	for (int i = 0; i < 3; ++i) {
		PriorityQueueNode const & node = monster.Nodes[i];
		int const x = static_cast<short>(node.Unknown00 & 0xFFFF);
		int const y = static_cast<short>(static_cast<unsigned>(node.Unknown00) >> 16);
		if (x == 6 && y == 5 && node.Key == 999.0f) {
			keys[0] = true;
		} else if (x == 5 && y == 8 && node.Key == 997.0f) {
			keys[1] = true;
		} else if (x == 7 && y == 7 && node.Key == 998.0f) {
			keys[2] = true;
		} else {
			cells = false;
		}
	}
	Check("spread: each node names its cell, keyed 1000 less the distance", cells && keys[0] && keys[1] && keys[2]);
	Check("spread: the farthest on top of the heap", monster.Queue->Nodes[1] != nullptr && monster.Queue->Nodes[1]->Key == 997.0f);
	Check("spread: LMost and RMost bracket the nodes", monster.Queue->LMost == &monster.Nodes[2]
		&& monster.Queue->RMost == &monster.Nodes[0]);

	// No more nodes than the rules allow.
	world.Rules.MaxVeinholeGrowth = 2;
	monster.RecalculateSpread();
	Check("spread: the rules' limit", monster.VeinCount == 2 && monster.NextFreeNodeIndex == 2 && monster.Queue->Count == 2);
	world.Rules.MaxVeinholeGrowth = 16;

	TargetIndex.Remove_Index(monster.Fetch_ID());
	VeinholeMonsterClass::ClearVeinGrowthData();
	--VeinholeMonsterClass::Array.Count;
	monster.Limbo();
	Game::IsActive = false;
	world.Reset();
}

} // namespace

int main()
{
	World world;
	TestSaves();
	TestSurface();
	TestRules();
	TestTheme();
	TestSpread(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
