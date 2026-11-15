// AnimTypeClass's INI reader (wave 18, lower range). Expected values by
// hand from the disassembly of 0x427D00: ObjectTypeClass's reader runs
// first (converted, real: it fails without a section); Shadow's change
// halves End toward zero or doubles it; Theater, NewTheater and AltPalette
// come from the art INI (CCINIClass::INI_Art) in the section named ID; Rate
// and RandomRate are 900 / n (0 below 1); the sound keys keep the old
// index for a name no sound has, except Report's -1; the type keys make
// what they name. The test types are DemandLoad, so Load2DArt(-1) does not
// go to the mixes; one has a picture of 12 frames, which Load2DArt
// measures.
// VERIFIES 0x427D00
#include "w12n_common.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particletypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void Write(CCINIClass & ini, char const * section, std::initializer_list<std::pair<char const *, char const *>> keys)
{
	for (auto const & key : keys) {
		ini.WriteString(section, key.first, key.second);
	}
}

AnimTypeClass & Made(char const * id)
{
	AnimTypeClass & type = *new AnimTypeClass(id);
	type.DemandLoad = true; // no mix look-ups in Load2DArt
	return type;
}

void TestShadow()
{
	CCINIClass ini;
	ini.WriteString("W18lShade", "Shadow", "yes");
	AnimTypeClass & type = Made("W18lShade");
	type.End = 10;
	type.LoopEnd = 8;
	Check("shadow: true", type.LoadFromINI(&ini));
	Check("shadow set: End halved, LoopEnd lowered", type.Shadow && type.End == 5 && type.LoopEnd == 5);
	type.LoopEnd = 2;
	Check("shadow unchanged: nothing", type.LoadFromINI(&ini) && type.End == 5 && type.LoopEnd == 2);

	ini.WriteString("W18lShade", "Shadow", "no");
	type.End = -3;
	type.LoopEnd = 4;
	Check("shadow cleared: End doubled, LoopEnd lowered", type.LoadFromINI(&ini) && !type.Shadow && type.End == -6
		&& type.LoopEnd == -6);
	ini.WriteString("W18lShade", "Shadow", "yes");
	type.End = -7;
	type.LoopEnd = -9;
	Check("shadow set: -7 halved toward zero, LoopEnd below kept", type.LoadFromINI(&ini) && type.End == -3
		&& type.LoopEnd == -9);
	// End= read afterwards overrides the halving.
	ini.WriteString("W18lShade", "Shadow", "no");
	ini.WriteString("W18lShade", "End", "40");
	type.LoopEnd = 100;
	Check("shadow cleared, End=: the key wins, LoopEnd lowered before it", type.LoadFromINI(&ini) && type.End == 40
		&& type.LoopEnd == -6);

	// No section: ObjectTypeClass's reader fails, nothing read.
	AnimTypeClass & other = Made("W18lNoSection");
	other.End = 10;
	other.Rate = 7;
	Check("no section: false", !other.LoadFromINI(&ini));
	Check("no section: kept", other.End == 10 && other.Rate == 7 && !other.Shadow);
}

void TestArt()
{
	CCINIClass & art = CCINIClass::INI_Art;
	CCINIClass ini;
	// The image is another section: the art keys of the ID's section are
	// this reader's own.
	Write(ini, "W18lPic", {{"Image", "W18LPICART"}, {"AltPalette", "no"}});
	Write(art, "W18lPic", {{"Theater", "yes"}, {"NewTheater", "yes"}, {"AltPalette", "yes"}});
	AnimTypeClass & pic = Made("W18lPic");
	Check("art: true", pic.LoadFromINI(&ini));
	Check("art: Theater, NewTheater and AltPalette from the art INI's ID section",
		std::strcmp(pic.ImageFile, "W18LPICART") == 0 && pic.Theater && pic.NewTheater && pic.AltPalette);

	// A picture: Theater and NewTheater not read; Load2DArt measures it.
	SHPStruct shape{};
	shape.Frames = 12;
	Write(ini, "W18lShape", {{"Image", "W18LSHAPEART"}});
	Write(art, "W18lShape", {{"Theater", "yes"}, {"NewTheater", "yes"}});
	AnimTypeClass & shaped = Made("W18lShape");
	shaped.Image = &shape;
	Check("picture: true", shaped.LoadFromINI(&ini));
	Check("picture: Theater and NewTheater not read", !shaped.Theater && !shaped.NewTheater);
	Check("picture: measured by Load2DArt", shaped.unknown_2A4 == 1 && shaped.End == 12 && shaped.LoopEnd == 12
		&& shaped.MiddleFrameIndex == 6 && shaped.MiddleFrameWidth == -1 && shaped.MiddleFrameHeight == -1);
	shaped.Image = nullptr;

	// No ImageFile: neither the art keys nor Load2DArt.
	Write(ini, "W18lBare", {{"Rate", "-1"}});
	Write(art, "W18lBare", {{"Theater", "yes"}, {"NewTheater", "yes"}});
	AnimTypeClass & bare = Made("W18lBare");
	bare.ImageFile[0] = '\0';
	Check("no image: true", bare.LoadFromINI(&ini));
	Check("no image: the art keys not read", bare.ImageFile[0] == '\0' && !bare.Theater && !bare.NewTheater
		&& bare.unknown_2A4 == 0);
	// Rate=-1 keeps the INI constructor's 1.
	Check("Rate=-1: kept", bare.Rate == 1);

	char const * const names[] = {"W18lPic", "W18lShape", "W18lBare"};
	for (char const * name : names) {
		art.Clear(name, nullptr);
	}
}

void TestValues()
{
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	int const sounds = VocClass::Array.Count;
	new VocClass("W18lBoom");
	new VocClass("W18lHiss");
	int const boom = sounds;
	int const hiss = sounds + 1;

	CCINIClass ini;
	Write(ini, "W18lPuff", {
		{"Layer", "Top"}, {"DoubleThick", "yes"}, {"Flat", "yes"}, {"Flamer", "yes"}, {"Normalized", "yes"},
		{"Translucent", "yes"}, {"Scorch", "yes"}, {"Crater", "yes"}, {"ForceBigCraters", "yes"}, {"Sticky", "yes"},
		{"PingPong", "yes"}, {"Reverse", "yes"}, {"PsiWarning", "yes"}, {"TiberiumChainReaction", "yes"},
		{"Rate", "7"}, {"Damage", "2.5"}, {"Start", "1"}, {"End", "20"}, {"LoopStart", "3"}, {"LoopEnd", "18"},
		{"LoopCount", "-1"}, {"Next", "W18lNext"}, {"DetailLevel", "2"}, {"TranslucencyDetailLevel", "1"},
		{"RandomLoopDelay", "4,9"}, {"Translucency", "50"}, {"IsTiberium", "yes"}, {"HideIfNoOre", "yes"},
		{"YSortAdjust", "-12"}, {"Elasticity", "0.25"}, {"MaxXYVel", "7.5"}, {"MinZVel", "1.5"},
		{"MakeInfantry", "2"}, {"Spawns", "W18lSpawn"}, {"SpawnCount", "3"}, {"IsMeteor", "yes"},
		{"IsVeins", "yes"}, {"TiberiumSpreadRadius", "4"}, {"TiberiumSpawnType", "W18lOre"},
		{"IsAnimatedTiberium", "yes"}, {"ShouldFogRemove", "no"}, {"IsFlamingGuy", "yes"}, {"RunningFrames", "6"},
		{"YDrawOffset", "-4"}, {"ZAdjust", "9"}, {"StartSound", "w18lhiss"}, {"Report", "W18lBoom"},
		{"StopSound", "W18lBoom"}, {"BounceAnim", "W18lNext"}, {"ExpireAnim", "<none>"},
		{"TrailerAnim", "W18lTrail"}, {"TrailerSeperation", "3"}, {"DamageRadius", "2"},
		{"Warhead", "W18lHE"}, {"Bouncer", "yes"}, {"Tiled", "yes"}, {"ShouldUseCellDrawer", "no"},
		{"UseNormalLight", "yes"}, {"SpawnsParticle", "W18lSpark"}, {"NumParticles", "5"},
		{"RandomRate", "30,60"},
	});
	AnimTypeClass & puff = Made("W18lPuff");
	AnimTypeClass * const expired = &Made("W18lOld");
	puff.ExpireAnim = expired;
	int const anims = AnimTypeClass::Array.Count;
	int const particles = ParticleTypeClass::Array.Count;
	Check("values: true", puff.LoadFromINI(&ini));
	Check("values: the layer", puff.Layer == Layer::Top);
	Check("values: the drawing flags", puff.DoubleThick && puff.Flat && puff.Flamer && puff.Normalized
		&& puff.Translucent && puff.Scorch && puff.Crater && puff.ForceBigCraters && puff.Sticky && puff.PingPong
		&& puff.Reverse && puff.PsiWarning && puff.TiberiumChainReaction);
	CheckIs("values: Rate 900 / 7", puff.Rate, 128);
	Check("values: the frames", puff.Damage == 2.5 && puff.Start == 1 && puff.End == 20 && puff.LoopStart == 3
		&& puff.LoopEnd == 18 && puff.LoopCount == -1);
	// Next and BounceAnim the same new type; TrailerAnim another; Spawns a
	// third: three made, in that order (Next, Spawns, TrailerAnim).
	Check("values: three anim types made", AnimTypeClass::Array.Count == anims + 3);
	if (AnimTypeClass::Array.Count == anims + 3) {
		Check("values: in the reader's order", AnimTypeClass::Array.Items[anims] == puff.Next
			&& AnimTypeClass::Array.Items[anims + 1] == puff.Spawns
			&& AnimTypeClass::Array.Items[anims + 2] == puff.TrailerAnim);
	}
	Check("values: Next and BounceAnim", puff.Next != nullptr && std::strcmp(puff.Next->ID, "W18lNext") == 0
		&& puff.BounceAnim == puff.Next);
	Check("values: Spawns", puff.Spawns != nullptr && std::strcmp(puff.Spawns->ID, "W18lSpawn") == 0
		&& puff.SpawnCount == 3);
	Check("values: ExpireAnim <none> is null", puff.ExpireAnim == nullptr);
	Check("values: TrailerAnim", puff.TrailerAnim != nullptr && std::strcmp(puff.TrailerAnim->ID, "W18lTrail") == 0
		&& puff.TrailerSeperation == 3);
	Check("values: the details and delays", puff.DetailLevel == 2 && puff.TranslucencyDetailLevel == 1
		&& puff.RandomLoopDelayMin == 4 && puff.RandomLoopDelayMax == 9 && puff.Translucency == 50);
	Check("values: the tiberium and bounce keys", puff.IsTiberium && puff.HideIfNoOre && puff.YSortAdjust == -12
		&& puff.Elasticity == 0.25 && puff.MaxXYVel == 7.5 && puff.MinZVel == 1.5 && puff.MakeInfantry == 2
		&& puff.IsMeteor && puff.IsVeins && puff.TiberiumSpreadRadius == 4 && puff.IsAnimatedTiberium);
	Check("values: the overlay made", puff.TiberiumSpawnType != nullptr
		&& std::strcmp(puff.TiberiumSpawnType->ID, "W18lOre") == 0);
	Check("values: fog, burning", !puff.ShouldFogRemove && puff.IsFlamingGuy && puff.RunningFrames == 6
		&& puff.YDrawOffset == -4 && puff.ZAdjust == 9);
	CheckIs("values: StartSound (any case) is the start sound", puff.Report, hiss);
	CheckIs("values: StopSound", puff.StopSound, boom);
	Check("values: the warhead made", puff.Warhead != nullptr && std::strcmp(puff.Warhead->ID, "W18lHE") == 0
		&& puff.DamageRadius == 2);
	Check("values: the last flags", puff.Bouncer && puff.Tiled && !puff.ShouldUseCellDrawer && puff.UseNormalLight);
	Check("values: the particle made, its index", ParticleTypeClass::Array.Count == particles + 1
		&& puff.SpawnsParticle == particles && puff.NumParticles == 5);
	// 900 / 30 and 900 / 60: the lowest above the highest, lowered to it.
	Check("values: RandomRate", puff.RandomRateMax == 15 && puff.RandomRateMin == 15);

	// Read again: everything found, nothing more made.
	Check("again: true", puff.LoadFromINI(&ini));
	Check("again: nothing made", AnimTypeClass::Array.Count == anims + 3
		&& ParticleTypeClass::Array.Count == particles + 1 && puff.SpawnsParticle == particles);

	// The sounds: Report only while the start sound is -1, and its unknown
	// name gives -1.
	Write(ini, "W18lReport", {{"Report", "W18lBoom"}});
	AnimTypeClass & report = Made("W18lReport");
	Check("Report: read for -1", report.LoadFromINI(&ini) && report.Report == boom && report.StopSound == -1);
	Write(ini, "W18lUnknown", {{"StartSound", "W18lNothing"}, {"Report", "W18lNothing"},
		{"StopSound", "W18lNothing"}});
	AnimTypeClass & unknown = Made("W18lUnknown");
	unknown.StopSound = hiss;
	Check("unknown names: -1, the stop sound kept", unknown.LoadFromINI(&ini) && unknown.Report == -1
		&& unknown.StopSound == hiss);
	Write(ini, "W18lKept", {{"StartSound", "W18lNothing"}, {"Report", "W18lBoom"}});
	AnimTypeClass & kept = Made("W18lKept");
	kept.Report = hiss;
	Check("an old start sound: kept, Report not read", kept.LoadFromINI(&ini) && kept.Report == hiss);

	// The rates: 0 below 1, -1 keeps, the highest at least 0.
	Write(ini, "W18lRates", {{"Rate", "0"}, {"RandomRate", "0,-1"}});
	AnimTypeClass & rates = Made("W18lRates");
	rates.RandomRateMin = 9;
	rates.RandomRateMax = 40;
	Check("rates: 0 and -1", rates.LoadFromINI(&ini) && rates.Rate == 0 && rates.RandomRateMin == 0
		&& rates.RandomRateMax == 40);
	Write(ini, "W18lNegative", {{"Rate", "-5"}, {"SpawnsParticle", "<none>"}});
	AnimTypeClass & negative = Made("W18lNegative");
	negative.RandomRateMin = 3;
	negative.RandomRateMax = -5;
	negative.SpawnsParticle = 4;
	Check("rates: below 1 is 0; no RandomRate, the highest raised to 0, the lowest lowered",
		negative.LoadFromINI(&ini) && negative.Rate == 0 && negative.RandomRateMax == 0
		&& negative.RandomRateMin == 0);
	CheckIs("SpawnsParticle <none>: -1", negative.SpawnsParticle, -1);
	// Nothing written: the type keys keep their values.
	Check("no type keys: kept", negative.Next == nullptr && negative.Warhead == nullptr && negative.Report == -1
		&& negative.Layer == Layer::Air && negative.ShouldUseCellDrawer);
}

} // namespace

int main()
{
	static World theWorld;
	RulesClass::Instance = &theWorld.Rules;
	TestShadow();
	TestArt();
	TestValues();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_animtypeini: all passed\n");
	return 0;
}
