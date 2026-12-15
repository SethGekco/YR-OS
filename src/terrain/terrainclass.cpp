#include "terrain/terrainclass.h"

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x71C070 TerrainClass::UnmarkAllOccupationBits(CoordStruct const &)
void TerrainClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 IsPassable= (Phobos 0.3): no bits were taken.
		if (Library::Delta3::Passable_Terrain(this)) {
			return;
		}
	}
	// Theater 1 is snow (YRpp TheaterType); the type is read unchecked.
	unsigned const bits = ScenarioClass::Instance->Theater == 1
		? static_cast<unsigned>(Type->SnowOccupationBits)
		: static_cast<unsigned>(Type->TemperateOccupationBits);
	// Leptons to cells, divided by 256 toward zero, then MapClass::GetCellAt.
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const found = MapClass::Instance.GetCellAt(cell);
	if ((bits & 1) != 0) {
		found->OccupationFlags &= ~0x4u;
	}
	if ((bits & 2) != 0) {
		found->OccupationFlags &= ~0x8u;
	}
	if ((bits & 4) != 0) {
		found->OccupationFlags &= ~0x10u;
	}
}

// gamemd 0x71D310 TerrainClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TerrainClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DCE, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Terrain;
	return 0;
}

// gamemd 0x71CFD0 TerrainClass::PointerExpired(AbstractClass *, bool)
void TerrainClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed);
	if (reinterpret_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
}

#include "runtime/crc.h"
#include "runtime/fixes.h"

// gamemd 0x71CF50 TerrainClass::ComputeCRC(CRCEngine &) const
void TerrainClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc);
	// FIX TerrainCRCNoType: the executable reads the type unchecked, so
	// a terrain object without a type reads through null (a fault); this
	// leaves its kind and id out.
	if (!Fixes::Enabled || Type != nullptr) {
		crc(static_cast<int>(Type->WhatAmI()));
		crc(Type->Fetch_ID());
	}
	crc(IsBurning);
	crc(IsCrumbling);
	crc(unknown_rect_D0.X);
	crc(unknown_rect_D0.Y);
}

#include "overlaytype/overlaytypeclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x71D000 TerrainClass::Unlimbo(CoordStruct const &, DirType)
bool TerrainClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (!ObjectClass::Unlimbo(coords, facing)) {
		return false;
	}
	// The cell under `coords`: each coordinate divided by 256 toward zero,
	// read once.
	short const cellX = static_cast<short>(coords.X / 256);
	short const cellY = static_cast<short>(coords.Y / 256);
	for (int i = 0; i < 8; ++i) {
		CellStruct cell;
		cell.X = static_cast<short>(Unsorted::AdjacentCell[i & 7].X + cellX);
		cell.Y = static_cast<short>(Unsorted::AdjacentCell[i & 7].Y + cellY);
		// A byte: it wraps.
		++MapClass::Instance.GetCellAt(cell)->BlockedNeighbours;
	}
	// CoordsToClient writes straight into the object (+0xD8), then the
	// view's corner is added.
	CoordStruct buffer;
	Point2D point{unknown_rect_D0.Width, unknown_rect_D0.Height};
	TacticalClass::Instance->CoordsToClient(GetRenderCoords(&buffer), &point);
	unknown_rect_D0.Width = point.X + TacticalClass::Instance->TacticalPos.X;
	unknown_rect_D0.Height = point.Y + TacticalClass::Instance->TacticalPos.Y;
	// The cell is looked up again for every read and write.
	Point2D const leptons{coords.X, coords.Y};
	CellClass * const under = MapClass::Instance.GetTargetCell(leptons);
	if (under->OverlayTypeIndex != -1 && OverlayTypeClass::ArrayItems[under->OverlayTypeIndex]->Tiberium) {
		under->OverlayTypeIndex = -1;
		under->OverlayData = 0;
	}
	return true;
}

#include "game/globals.h"
#include "game/initialvalues.h"
#include "radar/radarclass.h"
#include "target/targetindex.h"

DynamicVectorClass<TerrainClass *> & TerrainClass::Array = InitialValues::TerrainClass_Array; // 0xA8E988

// gamemd 0x71BB90 TerrainClass::TerrainClass(TerrainTypeClass*, CellStruct)
// The cell comes by address.
TerrainClass::TerrainClass(TerrainTypeClass * type, CellStruct const & cell)
	: ObjectClass() // 0x5F3900
{
	Animation.Value = 0;                                // +0xAC
	Animation.HasChanged = false;                       // +0xB0
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4
	Animation.Timer.TimeLeft = 0;                       // +0xBC
	Animation.Rate = 0;                                 // +0xC0
	Animation.Step = 1;                                 // +0xC4
	Type = type;                                        // +0xC8
	IsBurning = false;                                  // +0xCC
	IsCrumbling = false;                                // +0xCD
	unknown_rect_D0 = RectangleStruct{0, 0, 0, 0};      // +0xD0
	Create_ID(); // 0x410230, through the interface at +0x04
	Health = Type->Strength; // +0x6C; type +0xA0, unchecked
	CellStruct const zero{InitialValues::g_b0ecf0, InitialValues::g_b0ecf2}; // 0xB0ECF0
	if (cell.X != zero.X || cell.Y != zero.Y) {
		CoordStruct const center{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		if (!TerrainClass::Unlimbo(center, DirType(0))) { // 0x71D000, called directly
			ObjectClass::UnInit(); // 0x5F65F0
		}
	}
	// The timer again; its clock word (+0xB8) gets a stack word in the
	// original (the centre's Y, or nothing set when no cell was given)
	// and is left alone here.
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Timer.TimeLeft = 0;
	Animation.Rate = 0;
	Array.AddItem(this); // inlined
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the object out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
}

// gamemd 0x71BDF0 TerrainClass::TerrainClass()
void TerrainClass::ConstructNoInit()
{
	// ObjectClass's constructor (0x5F3900) ran when the C++ object was
	// made. The members, in the executable's words:
	Animation.Value = 0;                                // +0xAC
	Animation.HasChanged = false;                       // +0xB0
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
	Animation.Timer.TimeLeft = 0;                       // +0xBC
	Animation.Rate = 0;                                 // +0xC0
	Animation.Step = 1;                                 // +0xC4
	Type = nullptr;                                     // +0xC8
	IsBurning = false;                                  // +0xCC
	IsCrumbling = false;                                // +0xCD
	unknown_rect_D0 = RectangleStruct{0, 0, 0, 0};      // +0xD0
	// The four vtable words (0x7F522C, 0x7F5200, 0x7F5224, 0x7F521C) are
	// the language's part.
	Array.AddItem(this); // 0xA8E988, inlined
	// IndexClass::Add_Index inlined on the table at 0xB0E840 under the id
	// the object has (0x410220, through the interface at +0x04).
	TargetIndex.Add_Index(Fetch_ID(), this);
}

// gamemd 0x71BFB0 TerrainClass::Mark(MarkType)
bool TerrainClass::Mark(MarkType mark)
{
	if (!ObjectClass::Mark(mark)) { // 0x5F5850
		return false;
	}
	CellStruct buffer;
	CellStruct cell = *GetMapCoords(&buffer); // slot 110
	switch (mark) {
	case MarkType::Up:
		MapClass::Instance.RemoveContentAt(&cell, this); // 0x5687F0
		break;
	case MarkType::Down:
	case MarkType::ChangeRedraw: {
		MapClass::Instance.AddContentAt(&cell, this); // 0x5683C0
		// As in Unlimbo: CoordsToClient straight into the object (+0xD8),
		// then the view's corner added.
		CoordStruct coords;
		Point2D point{unknown_rect_D0.Width, unknown_rect_D0.Height};
		TacticalClass::Instance->CoordsToClient(GetRenderCoords(&coords), &point); // slot 43; 0x6D2140
		unknown_rect_D0.Width = point.X + TacticalClass::Instance->TacticalPos.X;   // +0xB0
		unknown_rect_D0.Height = point.Y + TacticalClass::Instance->TacticalPos.Y;  // +0xB4
		break;
	}
	default:
		break;
	}
	return true;
}

// gamemd 0x71C930 TerrainClass::Limbo()
bool TerrainClass::Limbo()
{
	if (!InLimbo) { // +0x81
		CellStruct buffer;
		CellStruct const at = *GetMapCoords(&buffer); // slot 110
		for (int i = 0; i < 8; ++i) {
			CellStruct around;
			around.X = static_cast<short>(Unsorted::AdjacentCell[i & 7].X + at.X);
			around.Y = static_cast<short>(Unsorted::AdjacentCell[i & 7].Y + at.Y);
			// A byte: it wraps.
			--MapClass::Instance.GetCellAt(around)->BlockedNeighbours; // +0x122
		}
		Point2D const leptons{Location.X, Location.Y}; // a copy of Location (+0x9C)
		MapClass::Instance.GetTargetCell(leptons)->OccupationFlags &= ~0x40u; // +0x124
	}
	CellStruct buffer;
	CellStruct const cell = *GetMapCoords(&buffer);
	bool const result = ObjectClass::Limbo(); // 0x5F4D30
	MapClass::Instance.GetCellAt(cell)->RecalcAttributes(-1); // 0x47D2B0
	if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		MapClass::Instance.ResetZones(cell);           // 0x56D460
		MapClass::Instance.RecalculateSubZones(cell);  // 0x584550
		RadarClass::Instance.QueueCell(&cell);          // 0x6551C0
	}
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TerrainClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFDF0 VectorClass<TerrainClass *>::~VectorClass() (deleting)
// gamemd 0x4EFE40 DynamicVectorClass<TerrainClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TerrainClass *>::~VectorClass();
// gamemd 0x4EB4C0 VectorClass<TerrainClass *>::operator==(VectorClass<TerrainClass *> const &) const
template bool VectorClass<TerrainClass *>::operator==(VectorClass<TerrainClass *> const &) const;
// gamemd 0x4EB500 VectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *)
template bool VectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *);
// gamemd 0x4EB640 DynamicVectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *)
template bool DynamicVectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *);
// gamemd 0x4EB5B0 VectorClass<TerrainClass *>::Clear()
template void VectorClass<TerrainClass *>::Clear();
// gamemd 0x4E87E0 DynamicVectorClass<TerrainClass *>::Clear()
template void DynamicVectorClass<TerrainClass *>::Clear();
// gamemd 0x4EB5E0 VectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const
template int VectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const;
// gamemd 0x4EB6F0 DynamicVectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const
template int DynamicVectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const;
// gamemd 0x4EB620 VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const
// gamemd 0x4E8810 VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const;
// gamemd 0x4E8830 VectorClass<TerrainClass *>::GetItem(int) const
template TerrainClass * VectorClass<TerrainClass *>::GetItem(int) const;

#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "tactical/tacticalclass.h"

// gamemd 0x71D160 TerrainClass::GetRenderDimensions(RectangleStruct *)
RectangleStruct * TerrainClass::GetRenderDimensions(RectangleStruct * result)
{
	// The view's corner (TacticalClass::Instance +0xB0, read unchecked in
	// the original) off the noted point (+0xD8, +0xDC).
	Point2D corner{0, 0};
	if (TacticalClass::Instance != nullptr) { // 0x887324
		corner = TacticalClass::Instance->TacticalPos;
	}
	int const x = unknown_rect_D0.Width - corner.X;
	int const y = unknown_rect_D0.Height - corner.Y;
	SHPStruct * const image = ObjectClass::GetImage(); // a direct call of 0x5F3E30
	if (image == nullptr) {
		*result = RectangleStruct{0, 0, 0, 0}; // 0xB0ECE0
		return result;
	}
	RectangleStruct start;
	image->GetFrameBounds(&start, 0);
	RectangleStruct middle;
	image->GetFrameBounds(&middle, image->Frames / 2); // +0x06, halved toward zero
	int const width = image->Width;   // +0x02
	int const height = image->Height; // +0x04
	// Drawing::Union inlined, with its extra pixel when the middle frame
	// reaches further right or down.
	RectangleStruct both;
	Drawing::Union(&both, start, middle);
	result->X = both.X - width / 2 + x;
	result->Y = both.Y - height / 2 + y;
	result->Width = both.Width;
	result->Height = both.Height;
	return result;
}

#include "game/globals.h"
#include "graphics/surface.h"

// gamemd 0x71CC50 TerrainClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
bool TerrainClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown; // never read
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr) { // 0xA8ED6B, 0xB73550
		if (!force && !NeedsRedraw) { // +0x80
			return false;
		}
		if (!IsOnMap || InLimbo) { // +0x74, +0x81
			return false;
		}
	}
	NeedsRedraw = false;
	RectangleStruct cut;
	Drawing::Intersect(&cut, *bounds, DSurface::ViewBounds, nullptr, nullptr); // 0x421B60; 0x886FA0
	*bounds = cut;
	int const viewX = DSurface::ViewBounds.X;
	int const viewY = DSurface::ViewBounds.Y;
	RectangleStruct size;
	GetRenderDimensions(&size); // slot 75
	int const left = size.X + viewX;
	int const top = size.Y + viewY;
	if (!(bounds->X < size.Width + left && bounds->Y < size.Height + top
			&& left < bounds->Width + bounds->X && top < bounds->Height + bounds->Y)) {
		return false;
	}
	CoordStruct where;
	Point2D point;
	// The view is read unchecked, as in the original.
	TacticalClass::Instance->CoordsToClient(GetRenderCoords(&where), &point); // slot 43; 0x6D2140
	if (bounds->X > DSurface::ViewBounds.X) {
		point.X += DSurface::ViewBounds.X - bounds->X;
	}
	if (bounds->Y > DSurface::ViewBounds.Y) {
		point.Y += DSurface::ViewBounds.Y - bounds->Y;
	}
	DrawIt(&point, bounds); // slot 69
	return true;
}

// gamemd 0x71CF30 TerrainClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TerrainClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

#include "drawing/shapedraw.h"
#include "lighting/lightconvertclass.h"
#include "techno/technoclass.h"

ConvertClass * TerrainClass::TiberiumPalette = nullptr; // 0x87F6BC

// gamemd 0x71C1B0 TerrainClass::DrawIt(Point2D const *, RectangleStruct const *) const
void TerrainClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	CellStruct where;
	CellClass * const cell = MapClass::Instance.GetCellAt(*GetMapCoords(&where)); // slot 110; 0x5657A0
	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}
	int frame = 0;
	if (Type->IsAnimated) { // +0xC8, +0x2B3
		frame = Animation.Value; // +0xAC
	} else if (IsCrumbling) { // +0xCD
		frame = Animation.Value + 1; // the flag's byte added
	} else if (Health < 2) { // +0x6C
		frame = 1;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 HasDamagedFrames=, HasCrumblingFrames=,
		// AnimationLength= (Phobos 0.4).
		frame = Library::Delta4::Terrain_Frame(this, frame, false);
	}
	Point2D point = *location;
	int const lift = TacticalClass::AdjustForZ(GetZ()); // slot 116; 0x6D20E0
	if (cell->LightConvert == nullptr) { // +0x34
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	ConvertClass * convert;
	int brightness;
	if (Type->SpawnsTiberium) { // +0x2B1
		convert = TiberiumPalette; // 0x87F6BC
		brightness = static_cast<short>(cell->Intensity_Normal); // +0x10A, a signed word
		point.Y -= 0x10;
	} else {
		convert = cell->LightConvert;
		brightness = static_cast<short>(cell->Intensity_Terrain); // +0x10C
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 art Palette= (Phobos 0.4): an object palette.
		convert = Library::Delta4::Terrain_Palette(Type, convert);
	}
	unsigned const flags = Type->IsAnimated || IsCrumbling ? 0x2E00 : 0x4E00;
	CC_Draw_Shape(DSurface::Temp, convert, image, frame, &point, bounds, flags, nullptr, -lift - 0xC, 2, // 0x4AED70; 0x887314
		brightness, 0, nullptr, 0, 0, 0);
	if (TechnoClass::DrawShadows) { // 0x822CF1
		CC_Draw_Shape(DSurface::Temp, cell->LightConvert, image, image->Frames / 2 + frame, &point, bounds, flags | 1,
			nullptr, -lift - 3, 0, 1000, 0, nullptr, 0, 0, 0);
	}
}

// gamemd 0x71C360 TerrainClass::DrawAgain(Point2D const &, RectangleStruct const &) const
void TerrainClass::DrawAgain(Point2D const & location, RectangleStruct const & bounds) const
{
	CellStruct where;
	CellClass * const cell = MapClass::Instance.GetCellAt(*GetMapCoords(&where)); // slot 110; 0x5657A0
	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}
	int frame = 0;
	if (IsCrumbling) { // +0xCD
		frame = Animation.Value + 1; // +0xAC, the flag's byte added
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 HasDamagedFrames= and the rest (Phobos 0.4).
		frame = Library::Delta4::Terrain_Frame(this, frame, true);
	}
	Point2D point = location;
	int const lift = TacticalClass::AdjustForZ(GetZ()); // slot 116; 0x6D20E0
	if (cell->LightConvert == nullptr) { // +0x34
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	ConvertClass * convert;
	int brightness;
	if (Type->SpawnsTiberium) { // +0xC8, +0x2B1
		convert = TiberiumPalette; // 0x87F6BC
		brightness = static_cast<short>(cell->Intensity_Normal); // +0x10A
		point.Y -= 0x10;
	} else {
		convert = cell->LightConvert;
		brightness = static_cast<short>(cell->Intensity_Terrain); // +0x10C
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 art Palette= (Phobos 0.4): an object palette.
		convert = Library::Delta4::Terrain_Palette(Type, convert);
	}
	CC_Draw_Shape(DSurface::Temp, convert, image, frame, &point, &bounds, 0xE00, nullptr, -lift - 4, 2, // 0x4AED70
		brightness, 0, nullptr, 0, 0, 0);
	if (TechnoClass::DrawShadows) { // 0x822CF1
		CC_Draw_Shape(DSurface::Temp, cell->LightConvert, image, image->Frames / 2 + frame, &point, &bounds, 0x601,
			nullptr, -lift - 2, 0, 1000, 0, nullptr, 0, 0, 0);
	}
}

#include "anim/animclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"

// gamemd 0x71C110 TerrainClass::MarkAllOccupationBits(CoordStruct const &)
void TerrainClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 IsPassable= (Phobos 0.3): no bits taken.
		if (Library::Delta3::Passable_Terrain(this)) {
			return;
		}
	}
	// Theater 1 is snow; the type is read unchecked (+0x2AC / +0x2A8).
	unsigned const bits = ScenarioClass::Instance->Theater == 1 // +0x1258
		? static_cast<unsigned>(Type->SnowOccupationBits)
		: static_cast<unsigned>(Type->TemperateOccupationBits);
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const found = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	if ((bits & 1) != 0) {
		found->OccupationFlags |= 0x4u; // +0x124
	}
	if ((bits & 2) != 0) {
		found->OccupationFlags |= 0x8u;
	}
	if ((bits & 4) != 0) {
		found->OccupationFlags |= 0x10u;
	}
}

// gamemd 0x71C4D0 TerrainClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int TerrainClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	(void)facing;
	(void)level;
	(void)source;
	(void)alt;
	CellStruct const * offset = GetFoundationData(false); // slot 66
	CellStruct const base = destination->MapCoords; // +0x24
	while (offset->X != 0x7FFF || offset->Y != 0x7FFF) {
		CellStruct const cell{static_cast<short>(offset->X + base.X), static_cast<short>(offset->Y + base.Y)};
		++offset;
		int const speedType = Type->WaterBound ? 5 : 1; // +0x2B0
		if (!MapClass::Instance.GetCellAt(cell)->CanThisExistHere(speedType, nullptr, nullptr)) { // 0x47C620
			return 7;
		}
	}
	return 0;
}

// gamemd 0x71C5B0 TerrainClass::Ignite()
bool TerrainClass::Ignite()
{
	if (IsCrumbling || IsBurning || Type->Armor != 6 || Type->SpawnsTiberium) { // +0xCD, +0xCC; +0x9C, +0x2B1
		return false;
	}
	int const draw = ScenarioClass::Instance->Random.Random(); // +0x218
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	coords.Z += 0x50;
	AnimClass * const anim = GameNew<AnimClass>(RulesClass::Instance->TreeFire.Items[draw & 1], coords, 0, 0xFF,
		0x600u, 0, false); // 0x1C8 bytes, 0x421EA0; rules +0xB94
	if (anim != nullptr) {
		anim->SetOwnerObject(this); // 0x424B50
		// The original lowers ZAdjust (+0x100) outside this check: a failed
		// allocation would crash there.
		anim->ZAdjust -= 0x14;
	}
	IsBurning = true;
	return true;
}

// gamemd 0x71C6B0 TerrainClass::Extinguish()
void TerrainClass::Extinguish()
{
	if (!IsBurning) {
		return;
	}
	IsBurning = false;
	if (IsCrumbling || Health != 0) { // +0xCD; +0x6C
		return;
	}
	Disappear(true); // slot 55
	Mark(MarkType::Change); // slot 73
	if (!IsCrumbling) { // StartCrumbling (0x71C8E0) in line
		IsCrumbling = true;
		// The stage's timer started for 2 frames, at rate 2, from 0. The
		// clock word (+0xB8) gets a stack word in the original and is
		// left alone here.
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4, 0xA8ED84
		Animation.Timer.TimeLeft = 2; // +0xBC
		Animation.Rate = 2; // +0xC0
		Animation.Value = 0; // +0xAC
	}
}

// gamemd 0x71C8E0 TerrainClass::StartCrumbling() (?)
void TerrainClass::StartCrumbling()
{
	if (IsCrumbling) { // +0xCD
		return;
	}
	IsCrumbling = true;
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
	Animation.Rate = 2; // +0xC0
	Animation.Timer.TimeLeft = 2; // +0xBC
	Animation.Value = 0; // +0xAC
}
