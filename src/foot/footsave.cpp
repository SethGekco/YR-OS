// FootClass's slots of the AbstractClass interface (wave 16b, lower
// range): the movement state in a saved game, in the sync CRC and when a
// pointer expires, and the loading constructor the derived Loads run.

#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/teamclass.h"
#include "trigger/triggerimage.h"

#include <bit>
#include <cstdint>
#include <new>

namespace {

unsigned Word(unsigned char const (&bytes)[4])
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24;
}

void PutWord(unsigned char (&bytes)[4], unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes[i] = static_cast<unsigned char>(value >> (8 * i));
	}
}

// A destination list as Save writes it: the count, then each entry's four
// bytes (the saving process's address).
long Write_List(IStream * stream, DynamicVectorClass<AbstractClass *> const & list)
{
	unsigned char bytes[4];
	int const count = list.Count;
	PutWord(bytes, static_cast<unsigned>(count));
	long result = stream->Write(bytes, 4, nullptr); // slot 4 (+0x10)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		PutWord(bytes, TriggerImage::IdOf(list.Items[i]));
		result = stream->Write(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// A destination list as Load reads it back: the count, then the list
// constructed anew (VectorClass's constructor 0x4E0E80 with no storage,
// Count 0, CapacityIncrement 10: what the image held is forgotten, not
// freed) and each word appended (DynamicVectorClass::AddItem inlined; a
// word that does not fit is dropped). Each word is read into a cleared
// buffer.
long Read_List(IStream * stream, DynamicVectorClass<AbstractClass *> & list)
{
	unsigned char bytes[4] = {};
	long result = stream->Read(bytes, 4, nullptr); // slot 3 (+0x0C)
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(Word(bytes));
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsInitialized = true;
	list.IsAllocated = false;
	list.CapacityIncrement = 10;
	list.Count = 0;
	for (int i = 0; i < count; ++i) {
		unsigned char item[4] = {};
		result = stream->Read(item, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		list.AddItem(TriggerImage::FromId<AbstractClass>(Word(item)));
	}
	return 0;
}

// DynamicVectorClass::Remove inlined: every entry equal to `object` goes,
// the entries after it moving down.
void Remove_All(DynamicVectorClass<AbstractClass *> & list, AbstractClass const * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			if (i < list.Count) {
				--list.Count;
				for (int j = i; j < list.Count; ++j) {
					list.Items[j] = list.Items[j + 1];
				}
			}
			--i;
		}
	}
}

// CDTimerClass::GetTimeLeft inlined: the frames left, 0 once used up;
// TimeLeft as it is for a stopped timer.
int FramesLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// The squares of a 3-D point summed on the x87 stack (X, then Y, then Z),
// the table root (0x4CAC40) truncated (0x7C5F00).
int Length3(CoordStruct const & point)
{
	double const x = point.X;
	double const y = point.Y;
	double const z = point.Z;
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y)),
		FPU::Chop_Multiply(z, z));
	return FPU::Ftol(Math::sqrt(sum));
}

} // namespace

// gamemd 0x4D3540 FootClass::FootClass(NoInit)
void FootClass::ConstructNoInit()
{
	TechnoClass::ConstructNoInit(); // 0x6F4300
	// The two lists' vtables (0x7E91EC at +0x588 and +0x5AC) and the
	// object's four (0x7E8C94, 0x7E8C78, 0x7E8C70, 0x7E8C68) are the
	// language's part; the lists' words stay as they are.
	Locomotor = nullptr; // +0x674, nothing released
}

// gamemd 0x4DB3C0 FootClass::Load(IStream *)
long OPENYR_SYSTEM_CALL FootClass::Load(IStream * stream)
{
	if (Locomotor != nullptr) { // +0x674
		Locomotor->Release(); // slot 2
	}
	Locomotor = nullptr;
	long result = TechnoClass::Load(stream); // 0x70BF50
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Read_List(stream, unknown_abstract_array_588); // +0x588
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Read_List(stream, NavQueue); // +0x5AC
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The holder is cleared, released when it holds something (0x4E02C0;
	// it holds nothing here), cleared again, and filled by the locomotor
	// saved next; the load's answer is dropped.
	Locomotor = nullptr;
	void * loaded = nullptr;
	Platform_OleLoadFromStream(stream, LocomotionClass::IID_ILocomotion, &loaded); // 0x7E15F8; 0x7ED358
	Locomotor = static_cast<ILocomotion *>(loaded);
	unknown_5A0 = nullptr; // +0x5A0
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	auto here = [&swizzle](auto *& pointer) {
		swizzle.Swizzle(reinterpret_cast<void **>(&pointer)); // 0x6CF240
	};
	here(Team);             // +0x5D4
	here(NextTeamMember);   // +0x5D8
	here(Destination);      // +0x5A4
	here(LastDestination);  // +0x5A8
	here(MegaDestination);  // +0x5C8
	here(MegaTarget);       // +0x5CC
	swizzle.Swizzle(&unknown_5DC); // +0x5DC
	here(ParasiteEatingMe); // +0x694
	here(ParasiteImUsing);  // +0x69C
	// The constructor 0x405BE0 over the move sound's handle, nothing
	// stopped or freed first; it does not write the last word, which is
	// kept (as ObjectClass::Load does).
	unsigned const unused = MoveSoundAudioController.Unused;
	new (&MoveSoundAudioController) AudioController(); // +0x544
	MoveSoundAudioController.Unused = unused;
	IsMoveSoundPlaying = false; // +0x53C
	MoveSoundDelay = 0;         // +0x540
	for (int i = 0; i < NavQueue.Count; ++i) { // +0x5BC
		here(NavQueue.Items[i]);
	}
	for (int i = 0; i < unknown_abstract_array_588.Count; ++i) { // +0x598
		here(unknown_abstract_array_588.Items[i]);
	}
	return 0;
}

// gamemd 0x4DB690 FootClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL FootClass::Save(IStream * stream, int clearDirty)
{
	long result = TechnoClass::Save(stream, clearDirty); // 0x70C250
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Write_List(stream, unknown_abstract_array_588); // +0x598, +0x58C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	result = Write_List(stream, NavQueue); // +0x5BC, +0x5B0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// An IPersistStream holder filled by asking the locomotor
	// ({00000109-0000-0000-C000-000000000046}, the id at 0x820270). A
	// failure other than E_NOINTERFACE raises a COM error in the original
	// (0x7DC720); here the holder just stays empty. Without a locomotor
	// OleSaveToStream gets null and writes nothing; its answer is dropped.
	COM::IPersistStream * persist = nullptr;
	if (Locomotor != nullptr) {
		void * got = nullptr;
		long const asked = Locomotor->QueryInterface(LocomotionClass::IID_IPersistStream, &got); // slot 0
		if (static_cast<int>(asked) >= 0) {
			persist = static_cast<COM::IPersistStream *>(got);
		}
	}
	Platform_OleSaveToStream(persist, stream); // 0x7E15F4
	if (persist != nullptr) {
		persist->Release();
	}
	return 0;
}

// gamemd 0x4D9960 FootClass::PointerExpired(AbstractClass *, bool)
void FootClass::PointerExpired(AbstractClass * object, bool removed)
{
	TechnoClass::PointerExpired(object, removed); // 0x7077C0
	if (Team == object) { // +0x5D4
		Team = nullptr;
	}
	// The parasite inside goes when it has no health left, or outside a
	// started scenario.
	if (ParasiteEatingMe == object // +0x694
		&& (ParasiteEatingMe->Health == 0 || !Game::ScenarioStarted)) { // +0x6C; 0xA8ED5C
		ParasiteEatingMe = nullptr;
	}
	if (ParasiteEatingMe != nullptr && ParasiteEatingMe->Health > 0) {
		// Its own parasite half (slot 10, always as removed).
		bool half = true;
		if constexpr (Fixes::Enabled) {
			// FIX FootExpiredParasiteHalf: the executable calls through a
			// null parasite half; this skips it.
			half = ParasiteEatingMe->ParasiteImUsing != nullptr; // +0x69C
		}
		if (half) {
			ParasiteEatingMe->ParasiteImUsing->PointerExpired(object, true); // +0x69C
		}
	}
	if (object == this) {
		ParasiteEatingMe = nullptr;
	}
	if (NextTeamMember == object && removed && object != nullptr) { // +0x5D8
		NextTeamMember = NextTeamMember->NextTeamMember;
	}
	if (ArchiveTarget == object) { // +0x218
		SetArchiveTarget(nullptr); // 0x70C610
	}
	if (LastDestination == object) { // +0x5A8
		LastDestination = nullptr;
	}
	if (Destination == object) { // +0x5A4
		bool forget = true;
		// A techno that is not removed stays the destination while its
		// cell is sensed by the owner (read through a missing owner in the
		// executable).
		if (!removed && object != nullptr
			&& (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			CoordStruct coords;
			object->GetCoords(&coords); // slot 18
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
			bool owned = true;
			if constexpr (Fixes::Enabled) {
				// FIX FootExpiredNoOwner: the executable reads a missing
				// owner's index; this senses nothing.
				owned = Owner != nullptr; // +0x21C
			}
			if (owned && cell->IsSensedByHouse(Owner->ArrayIndex)) { // +0x21C, +0x30; 0x4870D0
				forget = false;
			}
		}
		// An Occupier soldier capturing a living object that is not being
		// sold keeps it (the executable reads a missing type's Occupier
		// through null).
		bool occupying = false;
		if (GetCurrentMission() == Mission::Capture && WhatAmI() == AbstractType::Infantry) { // slots 97, 11
			InfantryTypeClass const * const type = static_cast<InfantryClass const *>(this)->Type; // +0x6C0
			ObjectClass const * const target = static_cast<ObjectClass const *>(Destination);
			bool typed = true;
			if constexpr (Fixes::Enabled) {
				// FIX FootExpiredNoType: the executable reads a missing
				// soldier type's Occupier flag through null; this takes it
				// as no Occupier.
				typed = type != nullptr;
			}
			occupying = typed && type->Occupier // +0xEB4
				&& target != nullptr
				&& (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0
				&& target->IsAlive && target->Health > 0 // +0x90, +0x6C
				&& target->GetCurrentMission() != Mission::Selling; // slot 97
		}
		if (!occupying && forget) {
			unknown_5A0 = nullptr; // +0x5A0
			Destination = nullptr;
		}
	}
	if (MegaTarget == object) { // +0x5CC
		if (MegaTarget == nullptr) {
			MegaDestination = nullptr; // +0x5C8
		} else {
			// The attack-move goes on to the object's cell (the leptons
			// divided by 256 toward zero).
			CoordStruct coords;
			MegaTarget->GetCoords(&coords); // slot 18
			CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
			MegaDestination = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		}
		MegaTarget = nullptr;
	}
	if (MegaDestination == object) {
		MegaDestination = nullptr;
	}
	Remove_All(NavQueue, object);                   // +0x5B0, +0x5BC
	Remove_All(unknown_abstract_array_588, object); // +0x58C, +0x598
}

// gamemd 0x4DBAD0 FootClass::ComputeCRC(CRCEngine &) const
void FootClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoClass::ComputeCRC(crc); // 0x70C270
	crc(ThreatAvoidanceCoefficient); // +0x530; 0x4A1D90
	{
		// The cell's distance from the origin, summed as a short.
		double const x = CurrentMapCoords.X; // +0x558
		double const y = CurrentMapCoords.Y; // +0x55A
		double const sum = FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y));
		crc(static_cast<short>(FPU::Ftol(Math::sqrt(sum)))); // 0x4CAC40, 0x7C5F00; 0x4A1D30
	}
	crc(Length3(CurrentTunnelCoords)); // +0x568; 0x4A1D50
	crc(SpeedPercentage);              // +0x578
	crc(SpeedMultiplier);              // +0x580
	AbstractClass * const ids[4] = {Destination, LastDestination, Team, NextTeamMember}; // +0x5A4, +0x5A8, +0x5D4, +0x5D8
	for (AbstractClass * const pointer : ids) {
		if (pointer != nullptr) {
			crc(pointer->Fetch_ID()); // the IRTTITypeInfo interface's slot 4
		}
	}
	crc(FramesLeft(PathDelayTimer));    // +0x640
	crc(PathWaitTimes);                 // +0x64C
	crc(FramesLeft(unknown_timer_650)); // +0x650
	crc(Length3(unknown_point3d_678));  // +0x678
	crc(static_cast<char>(TubeIndex));     // +0x684; 0x4A1C10
	crc(static_cast<char>(TubeFaceIndex)); // +0x685
	crc(IsScanLimited);       // +0x688; 0x4A1CA0
	crc(IsInitiated);         // +0x689
	crc(ShouldScanForTarget); // +0x68A
	crc(unknown_bool_68B);    // +0x68B
	crc(IsDeploying);         // +0x68C
	crc(IsFiring);            // +0x68D
	crc(unknown_bool_6AF);    // +0x6AF
	crc(unknown_bool_6B0);    // +0x6B0
	crc(NavQueueLoops);       // +0x6B1
	crc(unknown_bool_6B2);    // +0x6B2
	crc(unknown_bool_6B3);    // +0x6B3
	crc(static_cast<char>(IonRippleBump)); // +0x6B4, through the char overload
}

void FootClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	TechnoClass::Pack_Image(image);
	if (Size() < 0x6C0) {
		return;
	}
	auto const putDouble = [image](int offset, double value) {
		std::uint64_t const bits = std::bit_cast<std::uint64_t>(value);
		Put32(image, offset, static_cast<unsigned>(bits));
		Put32(image, offset + 4, static_cast<unsigned>(bits >> 32));
	};
	auto const putCell = [image](int offset, CellStruct const & cell) {
		Put16(image, offset, static_cast<unsigned short>(cell.X));
		Put16(image, offset + 2, static_cast<unsigned short>(cell.Y));
	};
	auto const putCoord = [image](int offset, CoordStruct const & coord) {
		Put32(image, offset, static_cast<unsigned>(coord.X));
		Put32(image, offset + 4, static_cast<unsigned>(coord.Y));
		Put32(image, offset + 8, static_cast<unsigned>(coord.Z));
	};
	auto const putTimer = [image](int offset, CDTimerClass const & timer) {
		Put32(image, offset, static_cast<unsigned>(timer.StartTime));
		Put32(image, offset + 4, static_cast<unsigned>(timer.Clock));
		Put32(image, offset + 8, static_cast<unsigned>(timer.TimeLeft));
	};
	Put32(image, 0x520, static_cast<unsigned>(PlanningPathIdx));
	putCell(0x524, WaypointNearbyAccessibleCellDelta);
	putCell(0x528, WaypointCell);
	Put32(image, 0x52C, unknown_52C);
	putDouble(0x530, ThreatAvoidanceCoefficient);
	Put32(image, 0x538, static_cast<unsigned>(WalkedFramesSoFar));
	image[0x53C] = IsMoveSoundPlaying ? 1 : 0;
	Put32(image, 0x540, static_cast<unsigned>(MoveSoundDelay));
	putCell(0x558, CurrentMapCoords);
	putCell(0x55C, LastMapCoords);
	putCell(0x560, LastFlightMapCoords);
	putCell(0x564, CurrentJumpjetMapCoords);
	putCoord(0x568, CurrentTunnelCoords);
	Put32(image, 0x574, unused_574);
	putDouble(0x578, SpeedPercentage);
	putDouble(0x580, SpeedMultiplier);
	Put32(image, 0x5A0, IdOf(unknown_5A0));
	Put32(image, 0x5A4, IdOf(Destination));
	Put32(image, 0x5A8, IdOf(LastDestination));
	Put32(image, 0x5C4, static_cast<unsigned>(static_cast<int>(MegaMission)));
	Put32(image, 0x5C8, IdOf(MegaDestination));
	Put32(image, 0x5CC, IdOf(MegaTarget));
	image[0x5D0] = unknown_5D0;
	image[0x5D1] = AttackMoveTargetHeld ? 1 : 0;
	Put32(image, 0x5D4, IdOf(Team));
	Put32(image, 0x5D8, IdOf(NextTeamMember));
	Put32(image, 0x5DC, IdOf(unknown_5DC));
	for (int i = 0; i < 24; ++i) {
		Put32(image, 0x5E0 + 4 * i, static_cast<unsigned>(PathDirections[i]));
	}
	putTimer(0x640, PathDelayTimer);
	Put32(image, 0x64C, static_cast<unsigned>(PathWaitTimes));
	putTimer(0x650, unknown_timer_650);
	putTimer(0x65C, SightTimer);
	putTimer(0x668, BlockagePathTimer);
	Put32(image, 0x674, IdOf(Locomotor));
	putCoord(0x678, unknown_point3d_678);
	image[0x684] = static_cast<unsigned char>(TubeIndex);
	image[0x685] = static_cast<unsigned char>(TubeFaceIndex);
	image[0x686] = static_cast<unsigned char>(WaypointIndex);
	bool const flags687[11] = {ShouldScatterInNextIdle, IsScanLimited, IsInitiated, ShouldScanForTarget,
		unknown_bool_68B, IsDeploying, IsFiring, unknown_bool_68E, ShouldEnterAbsorber, ShouldEnterOccupiable,
		ShouldGarrisonStructure}; // +0x687 .. +0x691
	for (int i = 0; i < 11; ++i) {
		image[0x687 + i] = flags687[i] ? 1 : 0;
	}
	Put32(image, 0x694, IdOf(ParasiteEatingMe));
	Put32(image, 0x698, static_cast<unsigned>(LastBeParasitedStartFrame));
	Put32(image, 0x69C, IdOf(ParasiteImUsing));
	putTimer(0x6A0, ParalysisTimer);
	bool const flags6AC[13] = {unknown_bool_6AC, IsAttackedByLocomotor, IsLetGoByLocomotor, unknown_bool_6AF,
		unknown_bool_6B0, NavQueueLoops, unknown_bool_6B2, unknown_bool_6B3, false, IsCrushingSomething,
		FrozenStill, IsWaitingBlockagePath, unknown_bool_6B8}; // +0x6AC .. +0x6B8
	for (int i = 0; i < 13; ++i) {
		image[0x6AC + i] = flags6AC[i] ? 1 : 0;
	}
	image[0x6B4] = static_cast<unsigned char>(IonRippleBump); // a byte, not a flag
}

void FootClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	TechnoClass::Unpack_Image(image);
	if (Size() < 0x6C0) {
		return;
	}
	auto const getDouble = [image](int offset) {
		return std::bit_cast<double>(static_cast<std::uint64_t>(Get32(image, offset))
			| static_cast<std::uint64_t>(Get32(image, offset + 4)) << 32);
	};
	auto const getCell = [image](int offset) {
		return CellStruct{static_cast<short>(Get16(image, offset)), static_cast<short>(Get16(image, offset + 2))};
	};
	auto const getCoord = [image](int offset) {
		return CoordStruct{static_cast<int>(Get32(image, offset)), static_cast<int>(Get32(image, offset + 4)),
			static_cast<int>(Get32(image, offset + 8))};
	};
	auto const getTimer = [image](int offset, CDTimerClass & timer) {
		timer.StartTime = static_cast<int>(Get32(image, offset));
		timer.Clock = static_cast<int>(Get32(image, offset + 4));
		timer.TimeLeft = static_cast<int>(Get32(image, offset + 8));
	};
	PlanningPathIdx = static_cast<int>(Get32(image, 0x520));
	WaypointNearbyAccessibleCellDelta = getCell(0x524);
	WaypointCell = getCell(0x528);
	unknown_52C = Get32(image, 0x52C);
	ThreatAvoidanceCoefficient = getDouble(0x530);
	WalkedFramesSoFar = static_cast<int>(Get32(image, 0x538));
	IsMoveSoundPlaying = image[0x53C] != 0;
	MoveSoundDelay = static_cast<int>(Get32(image, 0x540));
	CurrentMapCoords = getCell(0x558);
	LastMapCoords = getCell(0x55C);
	LastFlightMapCoords = getCell(0x560);
	CurrentJumpjetMapCoords = getCell(0x564);
	CurrentTunnelCoords = getCoord(0x568);
	unused_574 = Get32(image, 0x574);
	SpeedPercentage = getDouble(0x578);
	SpeedMultiplier = getDouble(0x580);
	unknown_5A0 = FromId<AbstractClass>(Get32(image, 0x5A0));
	Destination = FromId<AbstractClass>(Get32(image, 0x5A4));
	LastDestination = FromId<AbstractClass>(Get32(image, 0x5A8));
	MegaMission = static_cast<Mission>(static_cast<int>(Get32(image, 0x5C4)));
	MegaDestination = FromId<AbstractClass>(Get32(image, 0x5C8));
	MegaTarget = FromId<AbstractClass>(Get32(image, 0x5CC));
	unknown_5D0 = image[0x5D0];
	AttackMoveTargetHeld = image[0x5D1] != 0;
	Team = FromId<TeamClass>(Get32(image, 0x5D4));
	NextTeamMember = FromId<FootClass>(Get32(image, 0x5D8));
	unknown_5DC = FromId<void>(Get32(image, 0x5DC));
	for (int i = 0; i < 24; ++i) {
		PathDirections[i] = static_cast<int>(Get32(image, 0x5E0 + 4 * i));
	}
	getTimer(0x640, PathDelayTimer);
	PathWaitTimes = static_cast<int>(Get32(image, 0x64C));
	getTimer(0x650, unknown_timer_650);
	getTimer(0x65C, SightTimer);
	getTimer(0x668, BlockagePathTimer);
	// The locomotor's word is not taken back: Load released the holder
	// and clears it again before it loads the saved locomotor (in the
	// original the saved address sits there meanwhile).
	unknown_point3d_678 = getCoord(0x678);
	TubeIndex = static_cast<signed char>(image[0x684]);
	TubeFaceIndex = static_cast<signed char>(image[0x685]);
	WaypointIndex = static_cast<signed char>(image[0x686]);
	bool * const flags687[11] = {&ShouldScatterInNextIdle, &IsScanLimited, &IsInitiated, &ShouldScanForTarget,
		&unknown_bool_68B, &IsDeploying, &IsFiring, &unknown_bool_68E, &ShouldEnterAbsorber, &ShouldEnterOccupiable,
		&ShouldGarrisonStructure};
	for (int i = 0; i < 11; ++i) {
		*flags687[i] = image[0x687 + i] != 0;
	}
	ParasiteEatingMe = FromId<FootClass>(Get32(image, 0x694));
	LastBeParasitedStartFrame = static_cast<int>(Get32(image, 0x698));
	ParasiteImUsing = FromId<ParasiteClass>(Get32(image, 0x69C));
	getTimer(0x6A0, ParalysisTimer);
	bool ignored = false; // +0x6B4 is a byte, read below
	bool * const flags6AC[13] = {&unknown_bool_6AC, &IsAttackedByLocomotor, &IsLetGoByLocomotor, &unknown_bool_6AF,
		&unknown_bool_6B0, &NavQueueLoops, &unknown_bool_6B2, &unknown_bool_6B3, &ignored,
		&IsCrushingSomething, &FrozenStill, &IsWaitingBlockagePath, &unknown_bool_6B8};
	for (int i = 0; i < 13; ++i) {
		*flags6AC[i] = image[0x6AC + i] != 0;
	}
	IonRippleBump = static_cast<signed char>(image[0x6B4]);
}
