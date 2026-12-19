#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlay/overlayclass.h"
#include "runtime/fixes.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"

#include <new>

namespace {

// The smudge lying on `cell` is taken off every cell of its picture: each
// cell forgets the smudge type and is redrawn (CellClass::MarkDiamondDirty).
// The picture's corner is this cell's own position less the offset its
// SmudgeData gives (the column is data % Width, the row data / Width).
// Inlined twice in the executable.
void ClearSmudgeAt(CellClass const * cell)
{
	if (cell->SmudgeTypeIndex == -1) { // +0x48
		return;
	}
	SmudgeTypeClass const * const smudge = SmudgeTypeClass::Array.Items[cell->SmudgeTypeIndex]; // 0xA8EC1C, unchecked
	CellStruct corner = cell->MapCoords; // +0x24
	int const data = cell->SmudgeData;   // +0x11F
	int const width = smudge->Width;     // +0x298
	// A smudge type without width divides by zero.
	if constexpr (Fixes::Enabled) {
		// FIX BuildingMarkSmudgeNoWidth: the executable divides the
		// smudge's data by its type's Width, a divide fault for 0; this
		// takes the cell itself as the corner (no cell is cleared either
		// way).
		if (width != 0) {
			corner.X = static_cast<short>(corner.X - data % width);
			corner.Y = static_cast<short>(corner.Y - data / width);
		}
	} else {
		corner.X = static_cast<short>(corner.X - data % width);
		corner.Y = static_cast<short>(corner.Y - data / width);
	}
	for (int row = 0; row < smudge->Height; ++row) {    // +0x29C
		for (int column = 0; column < smudge->Width; ++column) {
			CellStruct const at{static_cast<short>(corner.X + column), static_cast<short>(corner.Y + row)};
			MapClass::Instance.GetCellAt(at)->SmudgeTypeIndex = -1;
			MapClass::Instance.GetCellAt(at)->MarkDiamondDirty();
		}
	}
}

// The footprint and the ring of cells around it are redrawn: columns and
// rows -1 .. size of `origin`.
void RedrawAround(CellStruct origin, int width, int height)
{
	for (int row = 0; row < height + 2; ++row) {
		for (int column = 0; column < width + 2; ++column) {
			CellStruct const at{static_cast<short>(origin.X + static_cast<short>(column - 1)),
				static_cast<short>(origin.Y + static_cast<short>(row - 1))};
			MapClass::Instance.GetCellAt(at)->MarkForRedraw();
		}
	}
}

} // namespace

// gamemd 0x43F180 BuildingClass::Mark(MarkType)
// (Ghidra's FUN_0043F180; slot 73 of BuildingClass's vtable. Read beside
// the disassembly: the pseudocode confuses the cell temporaries.)
bool BuildingClass::Mark(MarkType mark)
{
	if (!TechnoClass::Mark(mark)) {
		return false;
	}
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110
	BuildingTypeClass * const type = Type;               // +0x520

	switch (mark) {
	case MarkType::Up:
		MapClass::Instance.RemoveContentAt(&origin, this);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 IsDestroyableObstacle= (Phobos 0.4): the
			// zones without it.
			Library::Delta4::Obstacle_Moved(this, false);
		}
		return true;

	case MarkType::Down:
	case MarkType::ChangeRedraw: {
		if (type->ToTile != nullptr) { // +0xE58
			// A building that turns into ground: every cell of the
			// footprint that could hold the building, does not show the
			// tile already and is not a road gets the tile; the building
			// itself then goes.
			if (IsCellOccupied(MapClass::Instance.GetCellAt(origin), static_cast<FacingType>(-1), -1, nullptr, true) == 0) { // slot 107
				int const width = type->GetFoundationWidth();
				int const height = type->GetFoundationHeight(false);
				bool placed = false;
				for (int row = 0; row < height; ++row) {
					for (int column = 0; column < width; ++column) {
						CellStruct const at{static_cast<short>(origin.X + column), static_cast<short>(origin.Y + row)};
						if (!MapClass::Instance.GetCellAt(at)->CanThisExistHere(type->SpeedType, type, Owner)) { // +0x67C; +0x21C
							continue;
						}
						if (MapClass::Instance.GetCellAt(at)->IsoTileTypeIndex == type->ToTile->ArrayIndex) { // +0x38; +0x294
							continue;
						}
						if (MapClass::Instance.GetCellAt(at)->Land == LandType::Road) { // +0xEC == 1
							continue;
						}
						ClearSmudgeAt(MapClass::Instance.GetCellAt(at));
						ObjectClass * const tile = type->ToTile->CreateObject(Owner); // type slot 35
						CoordStruct const where{at.X * 256 + 128, at.Y * 256 + 128, 0};
						// The answer is called through unchecked.
						if constexpr (Fixes::Enabled) {
							// FIX BuildingMarkToTileNoObject: the executable
							// puts down the null answer of a tile that
							// could not be made (no memory): a fault; this
							// places none.
							if (tile != nullptr) {
								tile->Unlimbo(where, static_cast<DirType>(0)); // slot 54
							}
						} else {
							tile->Unlimbo(where, static_cast<DirType>(0)); // slot 54
						}
						if (Owner == HouseClass::CurrentPlayer) { // 0xA83D4C
							CoordStruct const shroud = where;
							MapClass::Instance.RevealArea2(&shroud, 1, HouseClass::CurrentPlayer, false, false, false, true, false);
							CoordStruct const fog = where;
							MapClass::Instance.RevealArea2(&fog, 1, HouseClass::CurrentPlayer, false, false, false, true, true);
						}
						placed = true;
					}
				}
				RedrawAround(origin, width, height);
				if (placed) {
					SendToEachLink(RadioCommand::NotifyUnlink); // slot 160
					UnInit();                                    // slot 62
					return true;
				}
			}
			// Nothing placed: the mark is taken back.
			TechnoClass::Mark(MarkType::Up);
			return false;
		}
		if (type->Wall) { // +0x1571
			// A wall becomes its overlay, owned by the owner's country,
			// and the building goes. (The overlay registers itself; a
			// failed allocation only skips it.)
			(void)new (std::nothrow) OverlayClass(type->ToOverlay, origin, Owner->Type->ArrayIndex); // +0xE54; +0x34, +0xB8
			SendToEachLink(RadioCommand::NotifyUnlink); // slot 160
			UnInit();                                    // slot 62
			return true;
		}
		// Quirk kept: a blocked cell answers false without taking
		// TechnoClass's mark back (the tile path above does take it back).
		if (mark != MarkType::ChangeRedraw
			&& IsCellOccupied(MapClass::Instance.GetCellAt(origin), static_cast<FacingType>(-1), -1, nullptr, true) != 0) {
			return false;
		}
		MapClass::Instance.AddContentAt(&origin, this);
		// The position is the centre of the origin cell, as the type
		// places it (slot 27: on the ground there).
		CoordStruct centre{origin.X * 256 + 128, origin.Y * 256 + 128, 0};
		CoordStruct placedAt;
		SetLocation(*type->vt_entry_6C(&placedAt, &centre)); // slot 109
		// Every animation moves to its place on the building.
		CoordStruct renderTemporary;
		CoordStruct const render = *GetRenderCoords(&renderTemporary); // slot 43
		for (int slot = 0; slot < 21; ++slot) {
			AnimClass * const anim = Anims[slot]; // +0x55C
			if (anim == nullptr) {
				continue;
			}
			CoordStruct offset;
			// 0x887324, unchecked as in the original.
			TacticalClass::Instance->PixelToCoords(&offset, type->BuildingAnim[slot].Position); // +0xF7C + slot * 0x44
			CoordStruct const where{render.X + offset.X, render.Y + offset.Y, render.Z + offset.Z};
			anim->SetLocation(where); // slot 109
		}
		int const width = type->GetFoundationWidth();
		int const height = type->GetFoundationHeight(false);
		for (int row = 0; row < height; ++row) {
			for (int column = 0; column < width; ++column) {
				CellStruct const at{static_cast<short>(origin.X + column), static_cast<short>(origin.Y + row)};
				ClearSmudgeAt(MapClass::Instance.GetCellAt(at));
			}
		}
		RedrawAround(origin, width, height);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 IsDestroyableObstacle= (Phobos 0.4): the
			// zones with it (not again for a redraw).
			if (mark == MarkType::Down) {
				Library::Delta4::Obstacle_Moved(this, true);
			}
		}
		return true;
	}

	case MarkType::Change: {
		// The building's light and palette are worked out again and handed
		// to its animations.
		LightConvertClass * const palette = GetRemapColour();                          // slot 121
		int light = GetFlashingIntensity(static_cast<short>(GetCell()->Intensity_Normal)); // slots 111, 281; +0x10A
		// Under the iron curtain, or the target of the air strike on
		// record (the comparison's cast of `this` is the executable's).
		if (IsIronCurtained() // slot 88
			|| (Airstrike != nullptr
				&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? static_cast<ObjectClass *>(this) : nullptr))) { // +0x294; +0x50
			light = GetEffectTintIntensity(light);
		}
		LightDrawn = static_cast<short>(light); // +0x700
		for (AnimClass * const anim : Anims) {
			if (anim == nullptr) {
				continue;
			}
			if (anim->Type != nullptr && anim->Type->ShouldUseCellDrawer) { // +0xC8; +0x35C
				anim->LightConvert = palette;       // +0xD4
				anim->TintColor = light & 0xFFFF;   // +0xFC
			}
			// Every animation takes the building's translucency, 16 for
			// a building of translucency 15 that is hidden from view
			// (VisualCharacter 5); the whole array is written again for
			// each animation there is, and once more after the loop.
			int level = Translucency; // +0x6ED, sign-extended
			if (level == 15 && VisualCharacter(0, nullptr) == 5) { // slot 26
				level = 16;
			}
			for (AnimClass * const other : Anims) {
				if (other != nullptr) {
					other->TranslucencyLevel = static_cast<unsigned char>(level); // +0x178
				}
			}
		}
		int level = Translucency;
		if (level == 15 && VisualCharacter(0, nullptr) == 5) {
			level = 16;
		}
		for (AnimClass * const other : Anims) {
			if (other != nullptr) {
				other->TranslucencyLevel = static_cast<unsigned char>(level);
			}
		}
		return true;
	}

	default:
		return true;
	}
}
