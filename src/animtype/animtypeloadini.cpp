// AnimTypeClass's INI reader (wave 18, lower range).

#include "animtype/animtypeclass.h"

#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particletypeclass.h"
#include "types/warheadtypeclass.h"

namespace {

// 900 / n for a count of frames per second (Rate=, RandomRate=): 0 below 1
// (cdq, idiv).
int PerFrame(int n)
{
	return n < 1 ? 0 : 900 / n;
}

// A sound key: the VocClass index of its value (0x7514D0), or `kept` for
// no value or a name no sound has.
int Sound(INIClass * ini, char const * section, char const * key, int kept)
{
	char buffer[0x80];
	if (ini->ReadString(section, key, "", buffer, 0x80) == 0) { // 0x889F64
		return kept;
	}
	int const index = VocClass::FindIndex(buffer);
	return index == -1 ? kept : index;
}

} // namespace

// gamemd 0x427D00 AnimTypeClass::LoadFromINI(CCINIClass *)
bool AnimTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0, called directly
		return false;
	}
	char const * const section = ID; // +0x24
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180

	bool const shadow = ini->ReadBool(section, "Shadow", Shadow); // +0x372
	if (shadow != Shadow) {
		Shadow = shadow;
		if (!shadow) {
			End = static_cast<int>(static_cast<unsigned>(End) << 1); // +0x2C0; shl
		} else {
			End = End / 2; // cdq, sub, sar: toward zero
		}
		if (LoopEnd > End) { // +0x2BC
			LoopEnd = End;
		}
	}
	if (ImageFile[0] != '\0') { // +0x1F8
		if (Image == nullptr) { // +0xA4
			// From the art INI, in the section named ID (not ImageFile).
			Theater = art.ReadBool(section, "Theater", Theater);          // +0x22C
			NewTheater = art.ReadBool(section, "NewTheater", NewTheater); // +0x237
		}
		Load2DArt(-1); // slot 40: no theater letter
	}
	Layer = static_cast<enum Layer>(ini->ReadLayer(section, "Layer", static_cast<int>(Layer))); // +0x364; 0x477050
	AltPalette = art.ReadBool(section, "AltPalette", AltPalette); // +0x361; the art INI again
	DoubleThick = ini->ReadBool(section, "DoubleThick", DoubleThick); // +0x368
	Flat = ini->ReadBool(section, "Flat", Flat);                      // +0x369
	Flamer = ini->ReadBool(section, "Flamer", Flamer);                // +0x36C
	Normalized = ini->ReadBool(section, "Normalized", Normalized);    // +0x362
	Translucent = ini->ReadBool(section, "Translucent", Translucent); // +0x36A
	Scorch = ini->ReadBool(section, "Scorch", Scorch);                // +0x36B
	Crater = ini->ReadBool(section, "Crater", Crater);                // +0x36D
	ForceBigCraters = ini->ReadBool(section, "ForceBigCraters", ForceBigCraters); // +0x36E
	Sticky = ini->ReadBool(section, "Sticky", Sticky);                // +0x36F
	PingPong = ini->ReadBool(section, "PingPong", PingPong);          // +0x370
	Reverse = ini->ReadBool(section, "Reverse", Reverse);             // +0x371
	PsiWarning = ini->ReadBool(section, "PsiWarning", PsiWarning);    // +0x373
	TiberiumChainReaction = ini->ReadBool(section, "TiberiumChainReaction", TiberiumChainReaction); // +0x357
	int const rate = ini->ReadInteger(section, "Rate", -1);
	if (rate != -1) {
		Rate = PerFrame(rate); // +0x2B0
	}
	Damage = ini->ReadDouble(section, "Damage", Damage);          // +0x2A8
	Start = ini->ReadInteger(section, "Start", Start);            // +0x2B4
	End = ini->ReadInteger(section, "End", End);                  // +0x2C0
	LoopStart = ini->ReadInteger(section, "LoopStart", LoopStart); // +0x2B8
	LoopEnd = ini->ReadInteger(section, "LoopEnd", LoopEnd);       // +0x2BC
	LoopCount = ini->ReadInteger(section, "LoopCount", LoopCount); // +0x2C4

	char buffer[0x80];
	if (ini->ReadString(section, "Next", "", buffer, 0x80) != 0) {
		Next = FindOrAllocateIn(buffer, Array); // +0x2C8; 0x428F70 with 0x8B4150
	}
	DetailLevel = ini->ReadInteger(section, "DetailLevel", DetailLevel); // +0x2D4
	TranslucencyDetailLevel = ini->ReadInteger(section, "TranslucencyDetailLevel", TranslucencyDetailLevel); // +0x2D8
	Point2D delay{RandomLoopDelayMin, RandomLoopDelayMax}; // +0x2DC, +0x2E0
	Point2D read;
	Point2D const & loop = ini->ReadPoint2D(read, section, "RandomLoopDelay", delay); // 0x529880
	RandomLoopDelayMin = loop.X;
	RandomLoopDelayMax = loop.Y;
	Translucency = ini->ReadInteger(section, "Translucency", Translucency); // +0x2EC
	IsTiberium = ini->ReadBool(section, "IsTiberium", IsTiberium);         // +0x358
	HideIfNoOre = ini->ReadBool(section, "HideIfNoOre", HideIfNoOre);      // +0x359
	YSortAdjust = ini->ReadInteger(section, "YSortAdjust", YSortAdjust);   // +0x340
	Elasticity = ini->ReadDouble(section, "Elasticity", Elasticity);       // +0x310
	MaxXYVel = ini->ReadDouble(section, "MaxXYVel", MaxXYVel);             // +0x328
	MinZVel = ini->ReadDouble(section, "MinZVel", MinZVel);                // +0x318
	MakeInfantry = ini->ReadInteger(section, "MakeInfantry", MakeInfantry); // +0x34C
	if (ini->ReadString(section, "Spawns", "", buffer, 0x80) != 0) {
		Spawns = FindOrAllocateIn(buffer, Array); // +0x2F0
	}
	SpawnCount = ini->ReadInteger(section, "SpawnCount", SpawnCount); // +0x2F4
	IsMeteor = ini->ReadBool(section, "IsMeteor", IsMeteor);          // +0x356
	IsVeins = ini->ReadBool(section, "IsVeins", IsVeins);             // +0x355
	TiberiumSpreadRadius = ini->ReadInteger(section, "TiberiumSpreadRadius", TiberiumSpreadRadius); // +0x33C
	if (ini->ReadString(section, "TiberiumSpawnType", "", buffer, 0x80) != 0) {
		TiberiumSpawnType = OverlayTypeClass::FindOrAllocate(buffer); // +0x338; 0x5FEC70
	}
	IsAnimatedTiberium = ini->ReadBool(section, "IsAnimatedTiberium", IsAnimatedTiberium); // +0x360
	ShouldFogRemove = ini->ReadBool(section, "ShouldFogRemove", ShouldFogRemove);          // +0x374
	IsFlamingGuy = ini->ReadBool(section, "IsFlamingGuy", IsFlamingGuy);                   // +0x354
	RunningFrames = ini->ReadInteger(section, "RunningFrames", RunningFrames); // +0x350
	YDrawOffset = ini->ReadInteger(section, "YDrawOffset", YDrawOffset);       // +0x344
	ZAdjust = ini->ReadInteger(section, "ZAdjust", ZAdjust);                   // +0x348

	// StartSound is the start sound; only while that is -1 is Report read,
	// whose missing or unknown name gives -1 (not the old value).
	Report = Sound(ini, section, "StartSound", Report); // +0x2F8
	if (Report == -1) {
		Report = Sound(ini, section, "Report", -1);
	}
	StopSound = Sound(ini, section, "StopSound", StopSound); // +0x2FC

	// FindOrAllocate (0x428B80) in line, three times: null for "<none>" and
	// "none", the type of that name in Array, else a new one (null when the
	// allocation fails).
	if (ini->ReadString(section, "BounceAnim", "", buffer, 0x80) != 0) {
		BounceAnim = FindOrAllocate(buffer); // +0x300
	}
	if (ini->ReadString(section, "ExpireAnim", "", buffer, 0x80) != 0) {
		ExpireAnim = FindOrAllocate(buffer); // +0x304
	}
	if (ini->ReadString(section, "TrailerAnim", "", buffer, 0x80) != 0) {
		TrailerAnim = FindOrAllocate(buffer); // +0x308
	}
	TrailerSeperation = ini->ReadInteger(section, "TrailerSeperation", TrailerSeperation); // +0x30C
	DamageRadius = ini->ReadInteger(section, "DamageRadius", DamageRadius); // +0x334
	if (ini->ReadString(section, "Warhead", "", buffer, 0x80) != 0) {
		Warhead = WarheadTypeClass::FindOrAllocate(buffer); // +0x330; 0x75E3B0
	}
	Bouncer = ini->ReadBool(section, "Bouncer", Bouncer); // +0x35A
	Tiled = ini->ReadBool(section, "Tiled", Tiled);       // +0x35B
	ShouldUseCellDrawer = ini->ReadBool(section, "ShouldUseCellDrawer", ShouldUseCellDrawer); // +0x35C
	UseNormalLight = ini->ReadBool(section, "UseNormalLight", UseNormalLight); // +0x35D
	char particle[0x20];
	if (ini->ReadString(section, "SpawnsParticle", nullptr, particle, 0x20) != 0) { // a null default
		SpawnsParticle = ParticleTypeClass::FindOrAllocate(particle); // +0x2CC; 0x645430, an index
	}
	NumParticles = ini->ReadInteger(section, "NumParticles", NumParticles); // +0x2D0

	Point2D none{-1, -1};
	Point2D const & random = ini->ReadPoint2D(read, section, "RandomRate", none);
	if (random.X != -1) {
		RandomRateMin = PerFrame(random.X); // +0x2E4
	}
	if (random.Y != -1) {
		RandomRateMax = PerFrame(random.Y); // +0x2E8
	}
	if (RandomRateMax < 0) {
		RandomRateMax = 0;
	}
	if (RandomRateMin > RandomRateMax) {
		RandomRateMin = RandomRateMax;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 Palette (1.07): the library's keys.
		Library::Read_Anim_Type(this, ini);
	}
	return true;
}
