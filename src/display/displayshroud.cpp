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

// gamemd 0x4ACBC0 DisplayClass::GrowFog() (?)
void DisplayClass::GrowFog()
{
	unsigned const center = static_cast<unsigned>(CellFlag::CenterRevealed);
	unsigned const edge = static_cast<unsigned>(CellFlag::EdgeRevealed);
	unsigned const mark = static_cast<unsigned>(CellFlag::IsPlot);
	CellIteratorReset(); // 0x578350
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		if ((cell->Flags & center) == 0 && (cell->Flags & edge) != 0) { // +0x140
			cell->Flags |= mark;
		}
	}
	SeeGroundObjects(false, 1); // 0x4ADFF0
	CellIteratorReset();
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		if ((cell->Flags & mark) != 0) {
			cell->Flags &= ~mark;
			CellStruct const at = cell->MapCoords; // +0x24, copied to the stack
			FogCell(at); // 0x4ACC50
		}
	}
}

// gamemd 0x4ACC50 DisplayClass::FogCell(CellStruct const &) (?)
void DisplayClass::FogCell(CellStruct const & at)
{
	if (!CoordinatesLegal(at)) { // 0x568300
		return;
	}
	CellClass * const cell = GetCellAt(at); // 0x5657A0
	unsigned const revealed = static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed);
	bool const wasRevealed = (cell->Flags & revealed) != 0; // kept in the argument's stack slot
	cell->Foggedness = -2; // +0x121
	cell->Flags &= ~revealed; // +0x140
	if ((cell->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) { // +0x12C
		TacticalClass::Instance->RegisterCellAsVisible(cell); // 0x887324; 0x6DA7D0
	}
	for (int i = 0; i < 8; ++i) {
		CellStruct const next{static_cast<short>(at.X + Unsorted::AdjacentCell[i & 7].X), // 0x89F688
			static_cast<short>(at.Y + Unsorted::AdjacentCell[i & 7].Y)};
		CellClass * const neighbour = GetCellAt(next);
		CellStruct const coords = neighbour->MapCoords; // +0x24: the cell's own, not `next`
		int const occlusion = TacticalClass::Instance->GetOcclusion(coords, true); // 0x6D8700
		int const foggedness = static_cast<signed char>(neighbour->Foggedness); // +0x121, movsx
		if (occlusion == -2 && foggedness != -2) {
			FogCell(next);
		} else if (((neighbour->Flags & static_cast<unsigned>(CellFlag::CenterRevealed)) != 0
				|| occlusion != foggedness)
			&& occlusion >= 0 && foggedness >= -1) {
			neighbour->Foggedness = static_cast<char>(occlusion);
			neighbour->Flags = (neighbour->Flags & ~static_cast<unsigned>(CellFlag::CenterRevealed))
				| static_cast<unsigned>(CellFlag::EdgeRevealed);
			TacticalClass::Instance->RegisterCellAsVisible(neighbour);
		}
	}
	if (wasRevealed) {
		cell->FogCell(); // 0x486A70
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
