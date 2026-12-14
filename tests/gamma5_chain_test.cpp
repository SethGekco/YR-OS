// Library Gamma 5 (Ares 0.5), part E: Tiberium chain reactions. The
// [Tiberium] explosion keys and their defaults, the overlay explosion
// threshold and a ChainReaction=yes cell halving its ore. The hooks (the
// anim's explosion, the barrel, the wave and the tree) and the neighbours'
// INVISO animations are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestChain(World & world)
{
	LentRules lent;
	lent.Rules.TiberiumExplosionDamage = 75;
	WarheadTypeClass & c4 = *new WarheadTypeClass; // kept
	std::strcpy(c4.ID, "G5CHAINC4");
	lent.Rules.C4Warhead = &c4;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;

	static OverlayTypeClass blueImage;
	static OverlayTypeClass oreImage;
	blueImage.Tiberium = true;
	blueImage.ChainReaction = true;
	blueImage.ArrayIndex = 0;
	oreImage.Tiberium = true;
	oreImage.ArrayIndex = 1;
	static TiberiumClass blue;
	static TiberiumClass ore;
	std::strcpy(blue.ID, "G5BLUE");
	std::strcpy(ore.ID, "G5PLAINORE");
	blue.ArrayIndex = 0;
	blue.Image = &blueImage;
	blue.NumImages = 1;
	blue.NumFrames = 12;
	blue.Power = 40;
	ore.ArrayIndex = 1;
	ore.Image = &oreImage;
	ore.NumImages = 1;
	ore.NumFrames = 12;
	OverlayTypeClass * overlays[2] = {&blueImage, &oreImage};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlays, 2);
	TiberiumClass * kinds[2] = {&blue, &ore};
	LentArray<TiberiumClass *> lentKinds(TiberiumClass::Array, kinds, 2);
	rulesmd.WriteString("G5BLUE", "ExplosionWarhead", "none");
	rulesmd.WriteString("G5BLUE", "ExplosionDamage", "300");
	rulesmd.WriteString("G5BLUE", "Debris.Chance", "100");
	rulesmd.WriteString("General", "OverlayExplodeThreshold", "50");
	auto const readAll = [&]() {
		Library::Gamma5::Read_Tiberium(&blue, &rulesmd);
		Library::Gamma5::Read_Tiberium(&ore, &rulesmd);
		Library::Read_General(&rulesmd);
	};

	CellClass & cell = world.At(10, 10);
	auto const react = [&](int stage, int tries) {
		cell.OverlayTypeIndex = 0;
		cell.OverlayData = static_cast<unsigned char>(stage - 1);
		for (int i = 0; i < tries && cell.OverlayData == stage - 1; ++i) {
			Library::Gamma5::Chain_Reaction(&cell);
		}
		return cell.OverlayTypeIndex == -1 ? 0 : static_cast<int>(cell.OverlayData) + 1;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	readAll();
	Check("gamma4: gamemd's explosion", Library::Gamma5::Explosion_Damage(&blue) == 75
		&& Library::Gamma5::Explosion_Warhead(&blue) == &c4);
	Check("gamma4: any damage blows a barrel", Library::Gamma5::Overlay_Explodes(1));
	Check("gamma4: no reaction", react(12, 200) == 12);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	Check("explosion: the kind's keys", Library::Gamma5::Explosion_Damage(&blue) == 300
		&& Library::Gamma5::Explosion_Warhead(&blue) == nullptr && Library::Gamma5::Debris_Chance(&blue) == 100);
	Check("explosion: the defaults", Library::Gamma5::Explosion_Damage(&ore) == 75
		&& Library::Gamma5::Explosion_Warhead(&ore) == &c4 && Library::Gamma5::Debris_Chance(&ore) == 33);
	Check("explosion: Debris.Chance=100 always", Library::Gamma5::Debris_Rolls(&blue));
	Check("threshold: not at it", !Library::Gamma5::Overlay_Explodes(50));
	Check("threshold: above it", Library::Gamma5::Overlay_Explodes(51));
	Check("reaction: a full patch halved", react(12, 200) == 6);
	Check("reaction: an odd stage keeps the smaller half", react(7, 400) == 3);
	Check("reaction: not at the first stage", react(1, 200) == 1);
	cell.OverlayTypeIndex = 1;
	cell.OverlayData = 11;
	for (int i = 0; i < 200; ++i) {
		Library::Gamma5::Chain_Reaction(&cell);
	}
	Check("reaction: not without ChainReaction=yes", cell.OverlayTypeIndex == 1 && cell.OverlayData == 11);
	cell.OverlayTypeIndex = -1;
	cell.OverlayData = 0;

	Library::Clear();
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestChain(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
