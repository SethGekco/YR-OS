#include "display/displayclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "layer/layerclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

// gamemd 0x4ACAC0 DisplayClass::GrowShroud() (?)
void DisplayClass::GrowShroud()
{
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	unsigned const noFog = static_cast<unsigned>(AltCellFlag::NoFog);
	unsigned const toShroud = static_cast<unsigned>(CellFlag::FlagToShroud);
	for (int y = 0; y < 0x200; ++y) {
		for (int x = 0; x < 0x200; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (!CoordinatesLegal(at)) {
				continue;
			}
			CellClass * const cell = GetCellAt(at);
			if ((cell->AltFlags & noFog) == 0 && (cell->AltFlags & mapped) != 0) { // +0x12C
				cell->Flags |= toShroud; // +0x140
			}
		}
	}
	for (int y = 0; y < 0x200; ++y) {
		for (int x = 0; x < 0x200; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (!CoordinatesLegal(at)) {
				continue;
			}
			if ((GetCellAt(at)->Flags & toShroud) != 0) {
				GetCellAt(at)->Flags &= ~toShroud;
				ShroudCell(at);
			}
		}
	}
	SeeGroundObjects(false, 0);
	RedrawSidebar(1); // GScreenClass slot 14
}

// gamemd 0x4ACDA0 DisplayClass::ShroudCell(CellStruct const &) (?)
void DisplayClass::ShroudCell(CellStruct const & at)
{
	if (!CoordinatesLegal(at)) {
		return;
	}
	CellClass * const cell = GetCellAt(at);
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	unsigned const noFog = static_cast<unsigned>(AltCellFlag::NoFog);
	if ((cell->AltFlags & mapped) == 0) {
		return;
	}
	cell->AltFlags &= ~(mapped | noFog);
	TacticalClass::Instance->RegisterCellAsVisible(cell);
	for (int i = 0; i < 8; ++i) {
		CellStruct const next{static_cast<short>(Unsorted::AdjacentCell[i & 7].X + at.X),
			static_cast<short>(Unsorted::AdjacentCell[i & 7].Y + at.Y)};
		CellClass * const neighbour = GetCellAt(next);
		// Quirk kept: a neighbour is skipped when it is the cell itself,
		// which no AdjacentCell offset gives.
		if (next.X != at.X || next.Y != at.Y) {
			neighbour->AltFlags &= ~noFog;
			TacticalClass::Instance->RegisterCellAsVisible(neighbour);
		}
	}
}

// gamemd 0x4ADFF0 DisplayClass::SeeGroundObjects(bool, unsigned) (?)
void DisplayClass::SeeGroundObjects(bool skipBuildings, unsigned seen)
{
	LayerClass const & ground = LayerArray[2]; // 0x8A0390, the count read again every step
	for (int i = 0; i < ground.Count; ++i) {
		ObjectClass * const object = ground.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		if (object->WhatAmI() == AbstractType::Building && skipBuildings) {
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (techno->Owner->IsControlledByCurrentPlayer()) { // +0x21C
			if (techno->DiscoveredByCurrentPlayer) { // +0x41B
				object->See(0, seen); // slot 72
			}
		} else if (object->WhatAmI() == AbstractType::Building && RulesClass::Instance->AllyReveal // +0x17E7
			&& techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer)) {
			object->See(seen, 0);
		}
	}
}
