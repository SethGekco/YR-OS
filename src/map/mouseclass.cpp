#include "map/mouseclass.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapzonetables.h"
#include "overlaytype/overlaytypeclass.h"
#include "pending/seams_layers.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgetypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "terraintype/terraintypeclass.h"
#include "theater/theater.h"
#include "trigger/triggerimage.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

// gamemd 0x40D190 MouseClass::Instance initializer (?)
// gamemd 0x40D1B0 MouseClass::Instance exit routine (?)
// The one map object and every layer's view of it (map/mouseclass.h). The
// initializer runs the constructor (0x5BDA40) on 0x87F7E8 and registers
// its exit routine (0x40D1B0, the destructor's body on the object) with
// atexit.
MouseClass MouseClass::Instance;                            // 0x87F7E8
MapClass & MapClass::Instance = MouseClass::Instance;
DisplayClass & DisplayClass::Instance = MouseClass::Instance;
RadarClass & RadarClass::Instance = MouseClass::Instance;
PowerClass & PowerClass::Instance = MouseClass::Instance;
TabClass & TabClass::Instance = MouseClass::Instance;
ScrollClass & ScrollClass::Instance = MouseClass::Instance;

// gamemd 0x5BDA40 MouseClass::MouseClass()
MouseClass::MouseClass()
	: ScrollClass() // 0x692290
{
	// The vtable (0x7E1964) first.
	MouseCursorIsMini = false;    // +0x555C
	MouseCursorIndex = 0;         // +0x5560
	MouseCursorLastIndex = 0;     // +0x5564
	MouseCursorCurrentFrame = 0;  // +0x5568
	// Then the vtable 0x7E195C at +0x5518.
}

// gamemd 0x40D290 MouseClass::~MouseClass() (deleting)
MouseClass::~MouseClass()
{
	// The deleting form (and the exit routine 0x40D1B0, the same body on
	// 0x87F7E8 with no free) stores the vtables 0x7E1964 and 0x7E195C
	// (+0x5518), then for each strip, the last first, destroys its cameos
	// (Runtime::DestroyArray 0x40AFD0 with BuildType's destructor
	// 0x40D260, a bare `ret`) and runs 0x40D300 (a bare `ret`, the
	// destructor of the strip's +0x08) on it; then the radar layer's
	// destructor (0x652C00), and the free (0x7C8B3D) for bit 0 of its
	// flag: `delete` of a MouseClass here. The members' and bases' own
	// destructors run after this empty body.
}

namespace {

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

// The image's words written (Pack) or read back (Unpack); the field walk
// below is shared. Kept pointers and vector words are written only.
struct Packer
{
	unsigned char * Image;

	template<class T>
	void Word(int offset, T & value)
	{
		TriggerImage::Put32(Image, offset, static_cast<unsigned>(value));
	}
	void Half(int offset, short & value)
	{
		TriggerImage::Put16(Image, offset, static_cast<unsigned short>(value));
	}
	template<class T>
	void Byte(int offset, T & value)
	{
		Image[offset] = static_cast<unsigned char>(value);
	}
	void Float(int offset, float & value)
	{
		std::uint32_t bits = 0;
		std::memcpy(&bits, &value, 4);
		TriggerImage::Put32(Image, offset, bits);
	}
	template<class T>
	void Swizzled(int offset, T *& pointer)
	{
		TriggerImage::Put32(Image, offset, TriggerImage::IdOf(pointer));
	}
	template<class T>
	void Kept(int offset, T * const & pointer)
	{
		TriggerImage::Put32(Image, offset, TriggerImage::IdOf(pointer));
	}
	// A VectorClass's words after its vtable: Items, Capacity,
	// IsInitialized, IsAllocated.
	template<class T>
	void Vector(int offset, VectorClass<T> const & vector)
	{
		TriggerImage::Put32(Image, offset + 0x04, TriggerImage::IdOf(vector.Items));
		TriggerImage::Put32(Image, offset + 0x08, static_cast<unsigned>(vector.Capacity));
		Image[offset + 0x0C] = vector.IsInitialized ? 1 : 0;
		Image[offset + 0x0D] = vector.IsAllocated ? 1 : 0;
	}
	// And a DynamicVectorClass's two more: Count, CapacityIncrement.
	template<class T>
	void Dynamic(int offset, DynamicVectorClass<T> const & vector)
	{
		Vector(offset, static_cast<VectorClass<T> const &>(vector));
		TriggerImage::Put32(Image, offset + 0x10, static_cast<unsigned>(vector.Count));
		TriggerImage::Put32(Image, offset + 0x14, static_cast<unsigned>(vector.CapacityIncrement));
	}
};

struct Unpacker
{
	unsigned char const * Image;

	template<class T>
	void Word(int offset, T & value)
	{
		value = static_cast<T>(TriggerImage::Get32(Image, offset));
	}
	void Half(int offset, short & value)
	{
		value = static_cast<short>(TriggerImage::Get16(Image, offset));
	}
	template<class T>
	void Byte(int offset, T & value)
	{
		value = static_cast<T>(Image[offset]);
	}
	void Float(int offset, float & value)
	{
		std::uint32_t const bits = TriggerImage::Get32(Image, offset);
		std::memcpy(&value, &bits, 4);
	}
	template<class T>
	void Swizzled(int offset, T *& pointer)
	{
		pointer = TriggerImage::FromId<T>(TriggerImage::Get32(Image, offset));
	}
	template<class T>
	void Kept(int, T * const &)
	{
	}
	template<class T>
	void Vector(int, VectorClass<T> const &)
	{
	}
	template<class T>
	void Dynamic(int, DynamicVectorClass<T> const &)
	{
	}
};

template<class IO>
void Cell(IO & io, int offset, CellStruct & cell)
{
	io.Half(offset, cell.X);
	io.Half(offset + 2, cell.Y);
}

template<class IO>
void Point(IO & io, int offset, Point2D & point)
{
	io.Word(offset, point.X);
	io.Word(offset + 4, point.Y);
}

template<class IO>
void Rect(IO & io, int offset, RectangleStruct & rect)
{
	io.Word(offset, rect.X);
	io.Word(offset + 0x4, rect.Y);
	io.Word(offset + 0x8, rect.Width);
	io.Word(offset + 0xC, rect.Height);
}

template<class IO>
void Timer(IO & io, int offset, CDTimerClass & timer)
{
	io.Word(offset, timer.StartTime);
	io.Word(offset + 0x4, timer.Clock);
	io.Word(offset + 0x8, timer.TimeLeft);
}

template<class IO>
void Stage(IO & io, int offset, StageClass & stage)
{
	io.Word(offset, stage.Value);
	io.Byte(offset + 0x04, stage.HasChanged);
	Timer(io, offset + 0x08, stage.Timer);
	io.Word(offset + 0x14, stage.Rate);
	io.Word(offset + 0x18, stage.Step);
}

template<class IO>
void Strip(IO & io, int offset, StripClass & strip)
{
	Stage(io, offset, strip.Progress);
	io.Byte(offset + 0x1C, strip.AllowedToDraw);
	Point(io, offset + 0x20, strip.Location);
	Rect(io, offset + 0x28, strip.Bounds);
	io.Word(offset + 0x38, strip.Index);
	io.Byte(offset + 0x3C, strip.NeedsRedraw);
	io.Byte(offset + 0x3D, strip.unknown_3D);
	io.Byte(offset + 0x3E, strip.unknown_3E);
	io.Byte(offset + 0x3F, strip.unknown_3F);
	io.Word(offset + 0x40, strip.unknown_40);
	io.Word(offset + 0x44, strip.TopRowIndex);
	io.Word(offset + 0x48, strip.unknown_48);
	io.Word(offset + 0x4C, strip.unknown_4C);
	io.Word(offset + 0x50, strip.unknown_50);
	io.Word(offset + 0x54, strip.CameoCount);
	for (int i = 0; i < 75; ++i) {
		BuildType & cameo = strip.Cameos[i];
		int const at = offset + 0x58 + i * 0x34;
		io.Word(at, cameo.ItemIndex);
		io.Word(at + 0x04, cameo.ItemType);
		io.Word(at + 0x08, cameo.IsAlt);
		io.Swizzled(at + 0x0C, cameo.CurrentFactory);
		io.Word(at + 0x10, cameo.unknown_10);
		Stage(io, at + 0x14, cameo.Progress);
		io.Word(at + 0x30, cameo.FlashEndFrame);
	}
}

// Every declared field of the map object at its offset.
template<class IO>
void Fields(MouseClass & map, IO & io)
{
	// MapClass (and GScreenClass's three words).
	io.Word(0x04, map.ScreenShakeX);
	io.Word(0x08, map.ScreenShakeY);
	io.Word(0x0C, map.RedrawBitfield);
	io.Word(0x10, map.unknown_10);
	io.Kept(0x14, map.unknown_pointer_14);
	for (int i = 0; i < 13; ++i) {
		io.Kept(0x18 + i * 4, map.MovementZones[i]);
	}
	io.Word(0x4C, map.somecount_4C);
	io.Dynamic(0x50, map.ZoneConnections);
	io.Kept(0x68, map.LevelAndPassability);
	io.Word(0x6C, map.ValidMapCellCount);
	io.Kept(0x70, map.LevelAndPassabilityStruct2pointer_70);
	io.Word(0x74, map.unknown_74);
	io.Word(0x78, map.unknown_78);
	io.Word(0x7C, map.unknown_7C);
	for (int i = 0; i < 3; ++i) {
		io.Kept(0x80 + i * 4, map.unknown_80[i]);
		io.Dynamic(0x8C + i * 0x18, map.SubzoneTracking[i]);
	}
	io.Dynamic(0xD4, map.CellStructs1);
	Rect(io, 0xEC, map.MapRect);
	Rect(io, 0xFC, map.VisibleRect);
	io.Word(0x10C, map.CellIterator_NextX);
	io.Word(0x110, map.CellIterator_NextY);
	io.Word(0x114, map.CellIterator_CurrentY);
	io.Kept(0x118, map.CellIterator_NextCell);
	io.Word(0x11C, map.ZoneIterator_X);
	io.Word(0x120, map.ZoneIterator_Y);
	io.Word(0x124, map.MapCoordBounds.Left);
	io.Word(0x128, map.MapCoordBounds.Top);
	io.Word(0x12C, map.MapCoordBounds.Right);
	io.Word(0x130, map.MapCoordBounds.Bottom);
	io.Word(0x134, map.unknown_134);
	io.Vector(0x138, map.Cells);
	io.Word(0x148, map.LowestLevel);
	io.Word(0x14C, map.MaxWidth);
	io.Word(0x150, map.MaxHeight);
	io.Word(0x154, map.MaxNumCells);
	for (int i = 0; i < 0x100; ++i) {
		Timer(io, 0x158 + i * 0x10, map.Crates[i].CrateTimer);
		Cell(io, 0x158 + i * 0x10 + 0xC, map.Crates[i].Location);
	}
	io.Byte(0x1158, map.Redraws);
	io.Dynamic(0x115C, CellClass::TaggedCells);

	// DisplayClass.
	Cell(io, 0x1174, map.CurrentFoundation_CenterCell);
	Cell(io, 0x1178, map.CurrentFoundation_TopLeftOffset);
	io.Kept(0x117C, map.CurrentFoundation_Data);
	io.Byte(0x1180, map.PlacementNearBase);
	io.Byte(0x1181, map.PlacementUnshrouded);
	Cell(io, 0x1182, map.CurrentFoundationCopy_CenterCell);
	Cell(io, 0x1186, map.CurrentFoundationCopy_TopLeftOffset);
	io.Kept(0x118C, map.CurrentFoundationCopy_Data);
	io.Kept(0x1190, map.CurrentBuildingCopy);
	io.Kept(0x1194, map.CurrentBuildingTypeCopy);
	io.Word(0x1198, map.CurrentBuildingOwnerArrayIndexCopy);
	io.Byte(0x119C, map.FollowObject);
	io.Swizzled(0x11A0, map.ObjectToFollow);
	io.Swizzled(0x11A4, map.CurrentBuilding);
	io.Swizzled(0x11A8, map.CurrentBuildingType);
	io.Word(0x11AC, map.CurrentBuildingOwnerArrayIndex);
	io.Byte(0x11B0, map.RepairMode);
	io.Byte(0x11B1, map.SellMode);
	io.Byte(0x11B2, map.PowerToggleMode);
	io.Byte(0x11B3, map.PlanningMode);
	io.Byte(0x11B4, map.PlaceBeaconMode);
	io.Word(0x11B8, map.CurrentSWTypeIndex);
	io.Kept(0x11BC, map.unknown_11BC);
	io.Word(0x11C0, map.MovedWaypointStart.X);
	io.Word(0x11C4, map.MovedWaypointStart.Y);
	io.Word(0x11C8, map.MovedWaypointStart.Unknown_08);
	io.Byte(0x11CC, map.SavedMouseColor.R);
	io.Byte(0x11CD, map.SavedMouseColor.G);
	io.Byte(0x11CE, map.SavedMouseColor.B);
	io.Byte(0x11CF, map.DraggingRectangle);
	io.Byte(0x11D0, map.unknown_bool_11D0);
	Point(io, 0x11D4, map.unknown_11D4);
	Point(io, 0x11DC, map.unknown_11DC);

	// RadarClass.
	io.Word(0x11E4, map.unknown_11E4);
	io.Word(0x11E8, map.unknown_11E8);
	io.Word(0x11EC, map.unknown_11EC);
	io.Word(0x11F0, map.unknown_11F0);
	io.Word(0x11F4, map.unknown_11F4);
	io.Word(0x11F8, map.unknown_11F8);
	io.Word(0x11FC, map.unknown_11FC);
	io.Word(0x1200, map.unknown_1200);
	io.Word(0x1204, map.unknown_1204);
	io.Word(0x1208, map.unknown_1208);
	Rect(io, 0x120C, map.unknown_rect_120C);
	io.Kept(0x121C, map.unknown_121C);
	io.Kept(0x1220, map.unknown_1220);
	io.Dynamic(0x1224, map.unknown_cells_1224);
	io.Kept(0x123C, map.unknown_123C);
	io.Word(0x1240, map.unknown_1240);
	io.Word(0x1244, map.unknown_1244);
	Rect(io, 0x1248, map.unknown_rect_1248);
	io.Kept(0x1258, map.unknown_1258);
	io.Dynamic(0x125C, map.unknown_points_125C);
	io.Kept(0x1274, map.unknown_1274);
	for (int i = 0; i < 22; ++i) {
		io.Dynamic(0x1278 + i * 0x18, map.FoundationTypePixels[i]);
	}
	io.Float(0x1488, map.RadarSizeFactor);
	io.Word(0x148C, map.unknown_int_148C);
	io.Word(0x1490, map.unknown_1490);
	io.Word(0x1494, map.unknown_1494);
	io.Word(0x1498, map.unknown_1498);
	Rect(io, 0x149C, map.unknown_rect_149C);
	io.Word(0x14AC, map.unknown_14AC);
	io.Word(0x14B0, map.unknown_14B0);
	io.Word(0x14B4, map.unknown_14B4);
	io.Word(0x14B8, map.unknown_14B8);
	io.Byte(0x14BC, map.unknown_bool_14BC);
	io.Byte(0x14BD, map.unknown_bool_14BD);
	io.Kept(0x14C0, map.unknown_14C0.Event);
	io.Word(0x14C4, map.unknown_14C0.Stamp);
	io.Kept(0x14C8, map.unknown_14C0.EventType);
	io.Kept(0x14CC, map.unknown_14C0.AudioIndex);
	io.Word(0x14D0, map.unknown_14C0.Unused);
	io.Word(0x14D4, map.unknown_int_14D4);
	io.Byte(0x14D8, map.IsAvailableNow);
	io.Byte(0x14D9, map.unknown_bool_14D9);
	io.Byte(0x14DA, map.unknown_bool_14DA);
	Rect(io, 0x14DC, map.unknown_rect_14DC);
	Rect(io, 0x14EC, map.unknown_rect_14EC);
	io.Word(0x14FC, map.unknown_14FC);
	Timer(io, 0x1500, map.unknown_timer_1500);

	// PowerClass.
	io.Byte(0x150C, map.PowerNeedRedraw);
	Timer(io, 0x1510, map.unknown_timer_1510);
	io.Word(0x151C, map.unknown_151C);
	Timer(io, 0x1520, map.unknown_timer_1520);
	io.Word(0x152C, map.unknown_152C);
	io.Word(0x1530, map.unknown_1530);
	io.Word(0x1534, map.unknown_1534);
	io.Byte(0x1538, map.unknown_bool_1538);
	io.Word(0x153C, map.PowerOutput);
	io.Word(0x1540, map.PowerDrain);

	// SidebarClass.
	for (int i = 0; i < 4; ++i) {
		Strip(io, 0x1544 + i * 0xF94, map.Tabs[i]);
	}
	io.Word(0x5394, map.unknown_5394);
	io.Word(0x5398, map.unknown_5398);
	io.Word(0x539C, map.ActiveTabIndex);
	io.Word(0x53A0, map.unknown_53A0);
	io.Byte(0x53A4, map.HideObjectNameInTooltip);
	io.Byte(0x53A5, map.IsSidebarActive);
	io.Byte(0x53A6, map.SidebarNeedsRedraw);
	io.Byte(0x53A7, map.SidebarBackgroundNeedsRedraw);
	io.Byte(0x53A8, map.unknown_bool_53A8);
	for (int i = 0; i < 8; ++i) {
		io.Kept(0x53AC + i * 4, map.DiplomacyHouses[i]);
		io.Word(0x53CC + i * 4, map.DiplomacyKills[i]);
		io.Word(0x53EC + i * 4, map.DiplomacyOwned[i]);
		io.Word(0x540C + i * 4, map.DiplomacyPowerDrain[i]);
		io.Kept(0x542C + i * 4, map.DiplomacyColors[i]);
		io.Word(0x544C + i * 4, map.unknown_544C[i]);
		io.Word(0x546C + i * 4, map.unknown_546C[i]);
		io.Word(0x548C + i * 4, map.unknown_548C[i]);
		io.Word(0x54AC + i * 4, map.unknown_54AC[i]);
		io.Word(0x54CC + i * 4, map.unknown_54CC[i]);
		io.Word(0x54EC + i * 4, map.unknown_54EC[i]);
	}
	io.Byte(0x550C, map.unknown_550C);
	io.Word(0x5510, map.DiplomacyNumHouses);
	io.Byte(0x5514, map.unknown_bool_5514);
	io.Byte(0x5515, map.unknown_bool_5515);

	// TabClass (its second vtable at +0x5518 is Pack_Image's).
	io.Word(0x551C, map.TabData.TargetValue);
	io.Word(0x5520, map.TabData.LastValue);
	io.Byte(0x5524, map.TabData.NeedsRedraw);
	io.Byte(0x5525, map.TabData.ValueIncreased);
	io.Byte(0x5526, map.TabData.ValueChanged);
	io.Word(0x5528, map.TabData.ValueDelta);
	Timer(io, 0x552C, map.unknown_timer_552C);
	Timer(io, 0x5538, map.InsufficientFundsBlinkTimer);
	io.Byte(0x5544, map.ThumbActive);
	io.Byte(0x5545, map.MissionTimerPinged);
	io.Byte(0x5546, map.unknown_byte_5546);

	// ScrollClass.
	io.Word(0x5548, map.unknown_int_5548);
	io.Byte(0x554C, map.unknown_byte_554C);
	io.Word(0x5550, map.unknown_int_5550);
	io.Word(0x5554, map.unknown_int_5554);
	io.Byte(0x5558, map.unknown_byte_5558);
	io.Byte(0x5559, map.unknown_byte_5559);
	io.Byte(0x555A, map.unknown_byte_555A);

	// MouseClass (declared in DisplayClass).
	io.Byte(0x555C, map.MouseCursorIsMini);
	io.Word(0x5560, map.MouseCursorIndex);
	io.Word(0x5564, map.MouseCursorLastIndex);
	io.Word(0x5568, map.MouseCursorCurrentFrame);
}

// A ZoneConnectionClass's cell word as the 32-bit object holds it. The
// word is only ever compared with null; the constructor's -1 (0xFFFFFFFF)
// stays -1 on this host.
CellClass * ConnectionCellFromId(unsigned id)
{
	if (id == 0xFFFFFFFFu) {
		return reinterpret_cast<CellClass *>(static_cast<std::intptr_t>(-1));
	}
	return TriggerImage::FromId<CellClass>(id);
}

} // namespace

// No marker: not a game function (map/mouseclass.h).
void MouseClass::Pack_Image(unsigned char * image)
{
	std::memset(image, 0, ImageSize);
	TriggerImage::Put32(image, 0x0000, 0x7E1964); // MouseClass's vtable
	TriggerImage::Put32(image, 0x5518, 0x7E195C); // its second one
	Packer io{image};
	Fields(*this, io);
}

// No marker: not a game function (map/mouseclass.h).
void MouseClass::Unpack_Image(unsigned char const * image)
{
	Unpacker io{image};
	Fields(*this, io);
	// The executable reads a stale address here; null until the next
	// CellIteratorReset.
	CellIterator_NextCell = nullptr; // +0x118
}

// gamemd 0x5BE9B0 MouseClass::MouseClass(NoInitClass const &) (?)
void MouseClass::ConstructNoInit()
{
	SidebarClass::ConstructNoInit(); // 0x6A4F20
	// The vtables (0x7E1FBC, then 0x7EDFB4 at +0x00 and 0x7EDFAC at
	// +0x5518) are the language's part; the tab and scroll layers have no
	// loading constructor code of their own.
}

// gamemd 0x5BE970 MouseClass::GetCursorFrame(int) (?)
int MouseClass::GetCursorFrame(int cursor)
{
	return DisplayClass::Cursors[cursor].Frame; // 0x82D028 + 0x1C each, +0x00
}

// gamemd 0x5BE990 MouseClass::GetCursorCount(int) (?)
int MouseClass::GetCursorCount(int cursor)
{
	return DisplayClass::Cursors[cursor].Count; // +0x04
}

// gamemd 0x5BE6D0 MouseClass::Save(IStream *)
long MouseClass::Save(IStream * stream)
{
	long result = SidebarClass::Save(stream); // 0x6AC5E0, called directly
	if (Failed(result)) {
		return result;
	}
	int const theater = ScenarioClass::Instance->Theater; // 0xA8B230, +0x1258
	result = stream->Write(&theater, 4, nullptr); // slot +0x10
	if (Failed(result)) {
		return result;
	}
	// The executable writes the object itself (`this`, 0x556C bytes).
	std::vector<unsigned char> image(ImageSize);
	Pack_Image(image.data());
	result = stream->Write(image.data(), ImageSize, nullptr);
	if (Failed(result)) {
		return result;
	}
	result = stream->Write(LevelAndPassability, static_cast<unsigned long>(ValidMapCellCount * 4), nullptr); // +0x68, +0x6C
	if (Failed(result)) {
		return result;
	}
	for (unsigned short * const zones : MovementZones) { // +0x18, 13 of them
		result = stream->Write(zones, static_cast<unsigned long>(somecount_4C * 2), nullptr); // +0x4C
		if (Failed(result)) {
			return result;
		}
	}
	int const connections = ZoneConnections.Count; // +0x60
	result = stream->Write(&connections, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < connections; ++i) {
		ZoneConnectionClass const & connection = ZoneConnections.Items[i]; // +0x54, 0x10 each
		// The record is built in a stack buffer: its bytes 9 to 11 are
		// whatever the stack held there (0 here).
		unsigned char record[16] = {};
		TriggerImage::Put16(record, 0x0, static_cast<unsigned short>(connection.FromMapCoords.X));
		TriggerImage::Put16(record, 0x2, static_cast<unsigned short>(connection.FromMapCoords.Y));
		TriggerImage::Put16(record, 0x4, static_cast<unsigned short>(connection.ToMapCoords.X));
		TriggerImage::Put16(record, 0x6, static_cast<unsigned short>(connection.ToMapCoords.Y));
		record[0x8] = connection.unknown_bool_08 ? 1 : 0;
		TriggerImage::Put32(record, 0xC, TriggerImage::IdOf(connection.Cell));
		result = stream->Write(record, 16, nullptr);
		if (Failed(result)) {
			return result;
		}
	}
	int cells = 0;
	CellIteratorReset(); // 0x578350
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		CellStruct const coords = cell->MapCoords; // +0x24
		if (IsCellAllocated(coords)) { // 0x5657E0
			++cells;
		}
	}
	result = stream->Write(&cells, 4, nullptr);
	long const counted = result;
	if (Failed(result)) {
		return result;
	}
	CellIteratorReset();
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		CellStruct const coords = cell->MapCoords;
		if (IsCellAllocated(coords)) {
			Platform_OleSaveToStream(cell, stream); // ole32 0x7E15F4; its answer not looked at
			--cells;
		}
	}
	if (cells != 0) {
		return counted; // the count's write answer (quirk kept)
	}
	int count = CellClass::TaggedCells.Count; // +0x116C
	result = stream->Write(&count, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&CellClass::TaggedCells.Items[i], 4, nullptr); // +0x1160
		if (Failed(result)) {
			return result;
		}
	}
	count = CellStructs1.Count; // +0xE4
	result = stream->Write(&count, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&CellStructs1.Items[i], 4, nullptr); // +0xD8
		if (Failed(result)) {
			return result;
		}
	}
	return 0;
}

// gamemd 0x5BDF70 MouseClass::Load(IStream *)
long MouseClass::Load(IStream * stream)
{
	CellClass::TaggedCells.Clear(); // +0x115C, slot 3
	CellStructs1.Clear();           // +0xD4, slot 3
	long result = SidebarClass::Load(stream); // 0x6AC5D0, called directly
	if (Failed(result)) {
		return result;
	}
	// The saved theater: read and never used (quirk kept).
	int savedTheater = 0;
	result = stream->Read(&savedTheater, 4, nullptr); // slot +0x0C
	if (Failed(result)) {
		return result;
	}
	Theater::LastTheater = -1; // 0x822CF8
	DestructCells(); // slot 23
	::operator delete(LevelAndPassabilityStruct2pointer_70); // +0x70; 0x7C8B3D
	LevelAndPassabilityStruct2pointer_70 = nullptr;
	::operator delete(LevelAndPassability); // +0x68
	LevelAndPassability = nullptr;
	if (unknown_pointer_14 != nullptr) { // +0x14
		// The buckets' vector-deleting destructor (slot 0, flag 3), then
		// the table.
		delete[] unknown_pointer_14->Buckets;
		delete unknown_pointer_14;
	}
	unknown_pointer_14 = nullptr;
	for (DynamicVectorClass<SubzoneTrackingStruct> & tracking : SubzoneTracking) { // +0x8C, 3 of 0x18
		tracking.Clear(); // slot 3
	}
	for (unsigned short *& zones : MovementZones) { // +0x18, 13 of them
		delete[] zones; // 0x7C8B3D, no test for null
		zones = nullptr;
	}
	for (HashTable<unsigned, SubzoneConnectionStruct> *& table : unknown_80) { // +0x80
		if (table != nullptr) {
			delete[] table->Buckets;
			delete table;
			table = nullptr;
		}
	}
	Cells.Clear(); // +0x138, slot 3

	// The executable reads the image over the object itself (`this`).
	std::vector<unsigned char> image(ImageSize);
	result = stream->Read(image.data(), ImageSize, nullptr);
	if (Failed(result)) {
		return result;
	}
	Unpack_Image(image.data());
	ConstructNoInit(); // 0x5BE9B0 (behind the placement new's test of `this`)
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	for (StripClass & strip : Tabs) { // +0x1544, 4 of 0xF94
		for (BuildType & cameo : strip.Cameos) { // +0x58, 75 of 0x34
			swizzle.Swizzle(reinterpret_cast<void **>(&cameo.CurrentFactory)); // +0x0C
		}
	}
	swizzle.Swizzle(reinterpret_cast<void **>(&CurrentBuilding));     // +0x11A4
	swizzle.Swizzle(reinterpret_cast<void **>(&CurrentBuildingType)); // +0x11A8
	swizzle.Swizzle(reinterpret_cast<void **>(&ObjectToFollow));      // +0x11A0
	AllocateCells(); // slot 22
	InitCells();     // slot 24
	LevelAndPassabilityStruct2pointer_70 = nullptr; // +0x70
	LevelAndPassability = nullptr;                  // +0x68
	CreateEmptyMap(MapRect, true, 0, false); // slot 28: RadarClass's, 0x653F50; +0xEC
	if (LevelAndPassabilityStruct2pointer_70 != nullptr) {
		::operator delete(LevelAndPassabilityStruct2pointer_70);
		LevelAndPassabilityStruct2pointer_70 = nullptr;
	}
	if (LevelAndPassability != nullptr) {
		::operator delete(LevelAndPassability);
		LevelAndPassability = nullptr;
	}
	std::size_t const count = static_cast<std::size_t>(ValidMapCellCount); // +0x6C
	// Both arrays are left as the allocation had them (the stream fills
	// the first below); they are zeroed here.
	auto * const second = static_cast<LevelAndPassabilityStruct2 *>(::operator new(count * 10, std::nothrow)); // 0x7C8E17
	if (second != nullptr) {
		std::memset(second, 0, count * 10);
	}
	LevelAndPassabilityStruct2pointer_70 = second;
	auto * const entries = static_cast<CellLevelPassabilityStruct *>(
		::operator new(count * sizeof(CellLevelPassabilityStruct), std::nothrow));
	if (entries != nullptr) {
		std::memset(entries, 0, count * sizeof(CellLevelPassabilityStruct));
		for (std::size_t i = 0; i < count; ++i) {
			entries[i].CellPassability = 7; // OutsideMap
			entries[i].CellLevel = 0;
		}
	}
	LevelAndPassability = entries;
	unknown_pointer_14 = MapZoneTables::Make<unsigned>();
	for (int level = 0; level < 3; ++level) {
		int const scale = 1 << (level + 1);
		SubzoneTracking[level].Clear(); // slot 3
		// The map's area times 4 over 4, 16, 64 (idiv: toward zero).
		SubzoneTracking[level].CapacityIncrement = MapRect.Width * MapRect.Height * 4 / (scale * scale); // +0xA0 + 0x18 * level
		unknown_80[level] = MapZoneTables::Make<SubzoneConnectionStruct>(); // +0x80
	}
	result = stream->Read(LevelAndPassability, static_cast<unsigned long>(ValidMapCellCount * 4), nullptr);
	if (Failed(result)) {
		return result;
	}
	for (unsigned short *& zones : MovementZones) {
		zones = new unsigned short[static_cast<std::size_t>(somecount_4C)]; // 0x7C8E17; +0x4C
		result = stream->Read(zones, static_cast<unsigned long>(somecount_4C * 2), nullptr);
		if (Failed(result)) {
			return result;
		}
	}
	int connections = 0;
	result = stream->Read(&connections, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	ZoneConnections.Clear(); // +0x50, slot 3
	for (int i = 0; i < connections; ++i) {
		// The record's buffer holds the constructor's values first (both
		// cells 0,0, the flag clear, -1 in the last word; bytes 9 to 11 as
		// the stack had them, 0 here).
		unsigned char record[16] = {};
		TriggerImage::Put32(record, 0xC, 0xFFFFFFFFu);
		result = stream->Read(record, 16, nullptr);
		if (Failed(result)) {
			return result;
		}
		// The cell word is the saving process's address, not swizzled.
		ZoneConnectionClass const connection(
			CellStruct{static_cast<short>(TriggerImage::Get16(record, 0x0)), static_cast<short>(TriggerImage::Get16(record, 0x2))},
			CellStruct{static_cast<short>(TriggerImage::Get16(record, 0x4)), static_cast<short>(TriggerImage::Get16(record, 0x6))},
			record[0x8] != 0, ConnectionCellFromId(TriggerImage::Get32(record, 0xC)));
		ZoneConnections.AddItem(connection); // in line; its answer not looked at
	}
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		CellClass *& cell = Cells.Items[i]; // +0x13C
		if (cell != nullptr) {
			delete cell; // slot 8, flag 1
			cell = nullptr;
		}
	}
	int count32 = 0;
	result = stream->Read(&count32, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count32; ++i) {
		// Each new cell puts itself into the map (CellClass::Load).
		void * object = nullptr;
		Platform_OleLoadObjectFromStream(stream, Platform::UnknownId, &object); // ole32 0x7E15F8, the id at 0x7F7C90; its answer not looked at
	}
	result = stream->Read(&count32, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count32; ++i) {
		CellStruct cell{};
		result = stream->Read(&cell, 4, nullptr);
		if (Failed(result)) {
			return result;
		}
		CellClass::TaggedCells.AddItem(cell); // +0x115C, in line
	}
	result = stream->Read(&count32, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count32; ++i) {
		CellStruct cell{};
		result = stream->Read(&cell, 4, nullptr);
		if (Failed(result)) {
			return result;
		}
		CellStructs1.AddItem(cell); // +0xD4, in line
	}
	TerrainTypeClass::Init(ScenarioClass::Instance->Theater); // 0x71DCA0
	// Theater::LastTheater is -1 since the start of the load, so the
	// tiles are always read anew.
	if (ScenarioClass::Instance->Theater != Theater::LastTheater) {
		Seam::IsometricTileTypeClass_LoadTiles(ScenarioClass::Instance->Theater, true); // 0x545150
	} else {
		IsometricTileTypeClass::ClearUseCounts(); // 0x547110
	}
	IsometricTileTypeClass::LoadMapTiles(false, false);              // 0x546DA0
	OverlayTypeClass::Init(ScenarioClass::Instance->Theater);         // 0x5FE620
	BuildingTypeClass::Init(ScenarioClass::Instance->Theater);        // 0x45E970
	AnimTypeClass::Init(ScenarioClass::Instance->Theater);            // 0x427940
	SmudgeTypeClass::LoadFromIniList(ScenarioClass::Instance->Theater); // 0x6B5490
	unknown_11BC = nullptr; // +0x11BC
	Theater::LastTheater = ScenarioClass::Instance->Theater;
	return 0;
}
