#include "isotile/isometrictileclass.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "game/initialvalues.h"
#include "trigger/triggerimage.h"

// gamemd 0x40C7A0 IsometricTileClass::Array initializer (?)
// gamemd 0x40C7E0 IsometricTileClass::Array exit routine (?)
DynamicVectorClass<IsometricTileClass *> IsometricTileClass::Array; // 0x87F750

// gamemd 0x543780 IsometricTileClass::IsometricTileClass(int, CellStruct const&)
IsometricTileClass::IsometricTileClass(int typeIndex, CellStruct const & mapCoords)
{
	// ObjectClass::ObjectClass (0x5F3900), then the type and the four
	// vtables (0x7EC258, 0x7EC23C, 0x7EC234, 0x7EC22C).
	Type = IsometricTileTypeClass::Array.Items[typeIndex]; // 0xA8ED2C, +0xAC
	if (mapCoords.X != InitialValues::g_aa06d0 || mapCoords.Y != InitialValues::g_aa06d2) { // 0xAA06D0: the zero cell
		CoordStruct const coords{mapCoords.X * 256 + 128, mapCoords.Y * 256 + 128, 0};
		InLimbo = false; // +0x81
		SetLocation(coords); // through the class's own vtable slot 109 (0x7EC40C): 0x5F6940
		Mark(MarkType::Down); // slot 73 (+0x124), the answer dropped
	}
	// DynamicVectorClass::AddItem, inlined in the executable: a tile the
	// full vector cannot take is not listed. Quirk kept: a tile whose type
	// has a picture was deleted by Mark(Down) above (slot 73, 0x543330);
	// its address is listed all the same (see the declaration).
	Array.AddItem(this); // 0x87F750
}

// gamemd 0x543880 IsometricTileClass::~IsometricTileClass()
// gamemd 0x543B10 IsometricTileClass::~IsometricTileClass() (deleting)
IsometricTileClass::~IsometricTileClass()
{
	// The four vtables (0x7EC258, 0x7EC23C, 0x7EC234, 0x7EC22C) first.
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Limbo (0x543A40)'s steps inline, through the class's own slots.
	IsometricTileClass::Limbo();
	Type = nullptr; // +0xAC
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4),
	// from both lists.
	IsometricTileClass * const self = this;
	int index = Array.FindItemIndex(self); // 0x87F750
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	AbstractClass * const listener = this;
	index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x543AF0 IsometricTileClass::GetType() const (?)
ObjectTypeClass * IsometricTileClass::GetType() const
{
	return Type; // +0xAC
}

// gamemd 0x543A40 IsometricTileClass::Limbo() (?)
bool IsometricTileClass::Limbo()
{
	if (!Game::IsActive || InLimbo) { // 0xA8E9A0; +0x81
		return false;
	}
	Deselect();            // slot 84
	Disappear(true);       // slot 55
	Mark(MarkType::Up);    // slot 73, the answer dropped
	InLimbo = true;        // +0x81
	NeedsRedraw = false;   // +0x80
	return true;
}

// gamemd 0x543A10 IsometricTileClass::Unlimbo(CoordStruct const &, DirType) (?)
bool IsometricTileClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	(void)facing;
	InLimbo = false;                 // +0x81
	SetLocation(coords);             // slot 109
	return Mark(MarkType::Down);     // slot 73: its answer is left in AL
}

// gamemd 0x543B00 IsometricTileClass::DrawIt(Point2D const *, RectangleStruct const *) const (?)
void IsometricTileClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	(void)location;
	(void)bounds;
}

// gamemd 0x543330 IsometricTileClass::Mark(MarkType) (?)
bool IsometricTileClass::Mark(MarkType mark)
{
	IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(GetImage()); // slot 27
	if (file == nullptr || !ObjectClass::Mark(mark)) { // 0x5F5850
		return false;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int down = 0; down < Type->CellsDown; ++down) { // +0xAC, +0x2E8 (read each round)
		for (int across = 0; across < Type->CellsAcross; ++across) { // +0x2E4
			CellStruct origin;
			GetMapCoords(&origin); // slot 110
			CellStruct const at{static_cast<short>(origin.X + across), static_cast<short>(origin.Y + down)};
			if (!map.CoordinatesLegal(at)) { // 0x568300
				continue;
			}
			CellClass * const cell = map.GetCellAt(at); // 0x5657A0
			int const number = Type->CellsAcross * down + across;
			IsoTileCellImage const * const image = file->Cell(number); // +0x10
			if (image == nullptr) {
				continue;
			}
			// The cell's height in the tile (+0x28, a byte).
			char const height = image->unknown_28;
			if (mark == MarkType::Up) {
				// SubTileIndex is compared as an unsigned byte with the
				// whole number.
				if (cell->IsoTileTypeIndex == Type->ArrayIndex // +0x38, +0x294
					&& static_cast<unsigned char>(cell->SubTileIndex) == number) { // +0x11A
					cell->IsoTileTypeIndex = 0xFFFF;
					cell->SubTileIndex = 0;
					cell->Level = static_cast<char>(cell->Level - height); // +0x11B
				}
			} else if (mark == MarkType::Down || mark == MarkType::ChangeRedraw) {
				if (Type->ArrayIndex == IsometricTileTypeClass::ClearTile) { // 0xAA10B0
					cell->IsoTileTypeIndex = 0xFFFF;
					cell->SubTileIndex = 0;
				} else {
					cell->IsoTileTypeIndex = Type->ArrayIndex;
					cell->SubTileIndex = static_cast<char>(number);
					cell->SlopeIndex = static_cast<unsigned char>(Type->GetRampKind(number)); // 0x5471B0; +0x11C
					// The slope sets' piece 5 at its cells 0, 3, 6 and 9
					// (the jump tables 0x54374C and 0x543760) and piece 8
					// at its cells 0 to 3 become the ramps' first cells.
					auto const cornerOfFive = [](unsigned char sub) {
						return sub <= 9 && sub % 3 == 0;
					};
					if (cell->IsoTileTypeIndex == IsometricTileTypeClass::SlopeSetPieces + 5 // 0xABC1F8
						&& cornerOfFive(static_cast<unsigned char>(cell->SubTileIndex))) {
						cell->SubTileIndex = 0;
						cell->IsoTileTypeIndex = IsometricTileTypeClass::RampBase + 1; // 0xABC1D8
					}
					if (cell->IsoTileTypeIndex == IsometricTileTypeClass::SlopeSetPieces2 + 5 // 0xAA1098
						&& cornerOfFive(static_cast<unsigned char>(cell->SubTileIndex))) {
						cell->SubTileIndex = 0;
						cell->IsoTileTypeIndex = IsometricTileTypeClass::MMRampBase + 1; // 0xAA109C
					}
					if (cell->IsoTileTypeIndex == IsometricTileTypeClass::SlopeSetPieces + 8
						&& static_cast<unsigned char>(cell->SubTileIndex) <= 3) {
						cell->SubTileIndex = 0;
						cell->IsoTileTypeIndex = IsometricTileTypeClass::RampBase;
					}
					if (cell->IsoTileTypeIndex == IsometricTileTypeClass::SlopeSetPieces2 + 8
						&& static_cast<unsigned char>(cell->SubTileIndex) <= 3) {
						cell->IsoTileTypeIndex = IsometricTileTypeClass::MMRampBase;
						cell->SubTileIndex = 0;
					}
				}
				cell->SmudgeTypeIndex = -1; // +0x48
				cell->SmudgeData = 0;       // +0x11F
				int const overlay = cell->OverlayTypeIndex; // +0x44
				if (overlay >= 0x1B && overlay < 0x26) {
					cell->Flags &= ~0x20000u; // +0x140
					CoordStruct centre;
					cell->GetCoords(&centre); // slot 18
					int const x = centre.X + 0x180;
					int const y = centre.Y + 0x180;
					AnimTypeClass const * const cellAnim = OverlayTypeClass::ArrayItems[overlay]->CellAnim; // 0xA83D84, +0x29C
					for (int i = 0; i < AnimClass::Array.Count; ++i) { // 0xA8E9A8
						AnimClass * const anim = AnimClass::Array.Items[i];
						if (anim->Type == cellAnim // +0xC8
							&& anim->Location.X == x && anim->Location.Y == y && anim->Location.Z == centre.Z) { // +0x9C
							delete anim; // slot 8 with 1
							break;
						}
					}
				}
				cell->OverlayTypeIndex = -1; // +0x44
				cell->OverlayData = 0;       // +0x11E
				cell->Level = static_cast<char>(cell->Level + height);
				cell->SetupLAT(); // 0x47CA80
				for (int facing = 0; facing < 8; facing += 2) {
					cell->GetNeighbourCell(static_cast<FacingType>(facing))->SetupLAT(); // 0x481810
				}
			}
			cell->RecalcAttributes(-1); // 0x47D2B0
		}
	}
	if (mark == MarkType::Down || mark == MarkType::ChangeRedraw) {
		// The tile has done its work: off the map and deleted (slot 8
		// with 1). The caller must not touch it again.
		IsOnMap = false; // +0x74
		delete this;
	}
	return true;
}

// gamemd 0x543AB0 IsometricTileClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL IsometricTileClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x0E272DC0, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC0, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x543990 IsometricTileClass::Load(IStream *)
long OPENYR_SYSTEM_CALL IsometricTileClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) >= 0) {
		// The loading constructor in place (0x5F3B50 and the four vtables
		// 0x7EC258, 0x7EC23C, 0x7EC234, 0x7EC22C): nothing to do here.
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // 0xB0C110, +0xAC
	}
	return result;
}

// gamemd 0x5439F0 IsometricTileClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL IsometricTileClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

void IsometricTileClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	Put32(image, 0xAC, IdOf(Type));
}

void IsometricTileClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	Type = FromId<IsometricTileTypeClass>(Get32(image, 0xAC));
}
