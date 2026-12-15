#include "wave/waveclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "library/beta2.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "pending/seams_upper.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x75F330 WaveClass::DamageArea(CoordStruct const &) const
void WaveClass::DamageArea(CoordStruct const & location) const
{
	if (Owner == nullptr) { // +0x1D4
		return;
	}
	// The cell: each coordinate divided by 256 rounding toward zero.
	CellStruct const where{static_cast<short>(location.X / 256), static_cast<short>(location.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(where); // 0x5657A0
	WeaponTypeClass * weapon = Owner->GetWeapon(0)->WeaponType; // slot 254
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the warhead and ambient damage of the
		// weapon that made the wave.
		weapon = Owner->GetWeapon(Library::Gamma1::Wave_Weapon(this))->WeaponType;
	}
	// LIBRARY Delta4 AmbientDamage.Warhead= (Phobos 0.4).
	WarheadTypeClass * const warhead = Library::Points ? Library::Delta4::Ambient_Warhead(weapon) : weapon->Warhead; // +0xAC
	int damage = weapon->AmbientDamage; // +0x98

	// The bridge's objects for a wave at least four levels (the level
	// height computed at start-up, 0xB725C8) above a bridge head cell.
	ObjectClass * object = nullptr;
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
		&& LimboCoords.Z >= (cell->Level + 4) * InitialValues::g_b725c8) { // +0xBC; +0x11B
		object = cell->AltObject; // +0xE8
	} else {
		object = cell->FirstObject; // +0xE4
	}
	for (; object != nullptr; object = object->NextObject) { // +0x30
		// LIBRARY Delta4 AmbientDamage.IgnoreTarget= (Phobos 0.4).
		if (object != Owner && object->IsAlive && object->IsOnMap && !object->InLimbo // +0x90, +0x74, +0x81
			&& object->Health > 0 // +0x6C
			&& !(Library::Points && Library::Delta4::Ambient_Spares(weapon, object, Target))) {
			// Quirk kept: `damage` is not reset between objects.
			object->ReceiveDamage(&damage, 0, warhead, Owner, false, false, nullptr); // slot 91
		}
	}

	if (cell->OverlayTypeIndex != -1) { // +0x44
		OverlayTypeClass const * const overlay = OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]; // 0xA83D84
		// A ChainReaction overlay calls CellClass::ChainReaction
		// (0x489270) with the cell's coordinates: an empty function
		// (library.tsv: dropped).
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 ChainReaction= (Ares 0.5): Tiberian Sun's
			// reaction there.
			if (overlay->ChainReaction) {
				Library::Gamma5::Chain_Reaction(cell);
			}
		}
		// LIBRARY Gamma12 "Sonic Waves Respect Wall=no" (Ares 3.0).
		if (overlay->Wall && (Library::Points ? Library::Gamma12::Wave_Walls(warhead) : true)) { // +0x2A8
			cell->DamageWall(weapon->AmbientDamage); // 0x480CB0
		}
	}
	if (cell->Tile_Is_DestroyableCliff() // 0x486900
		&& ScenarioClass::Instance->Random.RandomRanged(0, 99) < RulesClass::Instance->CollapseChance) { // 0xA8B230 +0x218; +0x17CC
		MapClass::Instance.DestroyCliff(cell); // 0x581140
	}
}

// gamemd 0x760F50 WaveClass::Update()
void WaveClass::Update()
{
	switch (Type) { // +0xB0
	case WaveType::Sonic: {
		Update_Wave(); // 0x762AF0
		bool along = true;
		if constexpr (Library::Points) {
			// LIBRARY Beta2 custom beams (NPatch SE): a beam's wave
			// damages the cells it crosses only with BeamValue's 0x40.
			along = Library::Beta2::Beam_Damages_Along(this);
		}
		if (along) {
			for (int i = 0; i < Cells.Count; ++i) { // +0x200
				CoordStruct centre;
				DamageArea(*Cells.Items[i]->GetCellCoords(&centre)); // +0x1F4; 0x480A30
			}
		}
		break;
	}
	case WaveType::BigLaser:
	case WaveType::Laser:
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): every wave's ambient damage.
			if (Library::Gamma1::Wave_Damages(this)) {
				for (int i = 0; i < Cells.Count; ++i) {
					CoordStruct centre;
					DamageArea(*Cells.Items[i]->GetCellCoords(&centre));
				}
			}
		}
		LaserEC -= 6; // +0x1D0
		if (LaserEC < 32) {
			UnInit(); // slot 62
		}
		return;
	case WaveType::Magnetron:
		Update_Wave();
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): every wave's ambient damage.
			if (Library::Gamma1::Wave_Damages(this)) {
				for (int i = 0; i < Cells.Count; ++i) {
					CoordStruct centre;
					DamageArea(*Cells.Items[i]->GetCellCoords(&centre));
				}
			}
		}
		break;
	default:
		return;
	}
	if (--WaveEC < 0) { // +0x130
		UnInit();
		return;
	}
	ObjectClass::Update(); // 0x5F3E70
}

// gamemd 0x7610A0 WaveClass::UpdateMagnetron() (?)
void WaveClass::UpdateMagnetron()
{
	Update_Wave(); // 0x762AF0
	if (--WaveEC < 0) { // +0x130
		UnInit(); // slot 62
		return;
	}
	ObjectClass::Update(); // 0x5F3E70
}

// gamemd 0x7610D0 WaveClass::UpdateLaser() (?)
void WaveClass::UpdateLaser()
{
	LaserEC -= 6; // +0x1D0
	if (LaserEC < 32) {
		UnInit(); // slot 62, a jump
	}
}
