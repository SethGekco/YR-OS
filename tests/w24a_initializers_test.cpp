// The static initializers of wave 24a: each vector is an empty
// DynamicVectorClass (no storage, Count 0, Capacity 0, IsInitialized, not
// allocated, a growth step of 10), the two index tables all zero, and the
// globals built by their constructors as a fresh object of the same
// constructor is (the voxel cache with 4,000,000 bytes, the game's
// randomizer with seed 0). Read first thing in main, before anything adds
// to them. Expected values by hand from the disassembly of each
// initializer.
// VERIFIES 0x40BDD0
// VERIFIES 0x40C7A0
// VERIFIES 0x40EE40
// VERIFIES 0x40F490
// VERIFIES 0x40E770
// VERIFIES 0x4E6560
// VERIFIES 0x4E65E0
// VERIFIES 0x4E67E0
// VERIFIES 0x4E69E0
// VERIFIES 0x4E6DE0
// VERIFIES 0x4E6FE0
// VERIFIES 0x4E7060
// VERIFIES 0x4E70E0
// VERIFIES 0x4E7160
// VERIFIES 0x4E71E0
// VERIFIES 0x4E7260
// VERIFIES 0x4E7460
// VERIFIES 0x4E7660
// VERIFIES 0x4E7760
// VERIFIES 0x4E7860
// VERIFIES 0x4E7960
// VERIFIES 0x4E7AE0
// VERIFIES 0x4E7B60
// VERIFIES 0x5F6FF0
// VERIFIES 0x659090
// VERIFIES 0x65B160
// VERIFIES 0x65F9B0
// VERIFIES 0x68C330
// VERIFIES 0x6B23B0
// VERIFIES 0x6D1A60
// VERIFIES 0x6DCF80
// VERIFIES 0x6E4D60
// VERIFIES 0x6E5AE0
// VERIFIES 0x71A3D0
// VERIFIES 0x71E620
// VERIFIES 0x721640
// VERIFIES 0x7252D0
// VERIFIES 0x725350
// VERIFIES 0x7253D0
// VERIFIES 0x725450
// VERIFIES 0x7254D0
// VERIFIES 0x725550
// VERIFIES 0x7255D0
// VERIFIES 0x725650
// VERIFIES 0x7256D0
// VERIFIES 0x725750
// VERIFIES 0x7257D0
// VERIFIES 0x725850
// VERIFIES 0x74C380
// VERIFIES 0x40BD70
// VERIFIES 0x6E6A50
// VERIFIES 0x40F270
// VERIFIES 0x4E7DC0
// VERIFIES 0x4E7D10
// VERIFIES 0x40FF10
// VERIFIES 0x40D9F0
// VERIFIES 0x4E80A0
// VERIFIES 0x4E8060
// VERIFIES 0x4E7DF0
// VERIFIES 0x6C6B40
// VERIFIES 0x6CF070
// VERIFIES 0x40AD60
// VERIFIES 0x420120
// VERIFIES 0x40D200
// VERIFIES 0x40EB50
// VERIFIES 0x40EB90
// VERIFIES 0x40EBD0
// VERIFIES 0x40D9C0
// VERIFIES 0x4C60F0
// VERIFIES 0x646D20
// VERIFIES 0x646D90
// VERIFIES 0x646DC0
// VERIFIES 0x683280
// VERIFIES 0x6C6AD0
// VERIFIES 0x6F2AB0
// VERIFIES 0x6F2AF0
// VERIFIES 0x754B40
// VERIFIES 0x754B70
// VERIFIES 0x4E7CF0
// VERIFIES 0x6A4CE0
// VERIFIES 0x6CFBA0
// VERIFIES 0x4A8630
#include "abstracttype/abstracttypeclass.h"
#include "display/displayclass.h"
#include "layer/layerclass.h"
#include "mission/missioncontrolclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "evade/evadeclass.h"
#include "event/netqueue.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/mainloop.h"
#include "graphics/quaternion.h"
#include "graphics/voxeltables.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "lighting/alphalightingremapclass.h"
#include "locomotion/locomotionclass.h"
#include "messagelist/messagelistclass.h"
#include "mix/mixfileclass.h"
#include "platform/time.h"
#include "runtime/pkey.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "command/commandclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/versionclass.h"
#include "graphics/voxelcachepool.h"
#include "housetype/housetypeclass.h"
#include "isotile/isometrictileclass.h"
#include "mapseed/rmgcells.h"
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particletypeclass.h"
#include "platform/osversion.h"
#include "radar/radareventclass.h"
#include "radbeam/radbeam.h"
#include "radsite/radsiteclass.h"
#include "runtime/randomizer.h"
#include "runtime/randomstraw.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "target/targetindex.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "terrain/veinholemonsterclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/objecttypeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<typename T>
bool Empty(DynamicVectorClass<T> const & vector)
{
	return vector.Items == nullptr && vector.Capacity == 0 && vector.IsInitialized && !vector.IsAllocated
		&& vector.Count == 0 && vector.CapacityIncrement == 10;
}

template<typename T>
bool Zero(IndexClass<T> const & index)
{
	return index.IndexTable == nullptr && index.IndexCount == 0 && index.IndexSize == 0 && !index.IsSorted
		&& index.Archive == nullptr;
}

// A timer started at start-up on the system clock (16 ms ticks): a start
// at or before now and not long before it, no time left.
bool StartedOnSystemClock(int start, int timeLeft, unsigned now)
{
	return start != -1 && now - static_cast<unsigned>(start) < 0x1000u && timeLeft == 0;
}

template<typename T, int N>
bool Identity(T const (&table)[N])
{
	for (T const & entry : table) {
		if (entry.X != 0.0f || entry.Y != 0.0f || entry.Z != 0.0f || entry.W != 1.0f) {
			return false;
		}
	}
	return true;
}

template<int N>
bool FreshButtons(ShapeButtonClass const (&buttons)[N])
{
	for (ShapeButtonClass const & button : buttons) {
		if (button.IsToFlash || button.FlashDelay != 0 || button.FlashCounter != 0 || button.UseFlash
			|| button.DrawPosition.X != 0 || button.DrawPosition.Y != 0 || button.UseSidebarSurface
			|| button.Drawer != nullptr || button.IsAlpha || button.IsShapeLoaded || button.ShapeData != nullptr) {
			return false;
		}
	}
	return true;
}

bool FreshTimings(NetQueue::PlayerTiming const (&records)[7])
{
	for (NetQueue::PlayerTiming const & record : records) {
		if (record.unknown_00 != -1 || record.unknown_04 != 0 || record.unknown_08 != 0 || record.RoundTrip != 0
			|| record.Response != 0 || record.LastTime != 0) {
			return false;
		}
	}
	return true;
}

template<typename T>
bool EmptyBy(DynamicVectorClass<T> const & vector, int increment)
{
	return vector.Items == nullptr && vector.Capacity == 0 && vector.Count == 0
		&& vector.CapacityIncrement == increment;
}

} // namespace

int main()
{
	// The clocks first, before anything else reads them.
	unsigned const ticks = SystemTimer::GetTime();
	unsigned const milliseconds = Platform_TimeGetTime();
	Check("Game::FrameTimer: started on the system clock", StartedOnSystemClock(Game::FrameTimer.StartTime,
		Game::FrameTimer.TimeLeft, ticks));
	Check("Game::FrameDelayTimer: started on timeGetTime", Game::FrameDelayTimer.StartTime != -1
		&& milliseconds - static_cast<unsigned>(Game::FrameDelayTimer.StartTime) < 0x10000u
		&& Game::FrameDelayTimer.TimeLeft == 0);
	Check("TickStopwatch::Instance: running, nothing gathered", StartedOnSystemClock(TickStopwatch::Instance.Started,
		TickStopwatch::Instance.Accumulated, ticks));
	Check("Unsorted::Unknown_B05478: started on the system clock", StartedOnSystemClock(
		Unsorted::Unknown_B05478.StartTime, Unsorted::Unknown_B05478.TimeLeft, ticks));
	Check("TechnoClass::TalkBubbleTimer: started on the system clock", StartedOnSystemClock(
		TechnoClass::TalkBubbleTimer.StartTime, TechnoClass::TalkBubbleTimer.TimeLeft, ticks));
	Check("TechnoClass::Timer_B0EA80: started at frame 0", TechnoClass::Timer_B0EA80.StartTime == 0
		&& TechnoClass::Timer_B0EA80.TimeLeft == 0);
	Check("Game::Network::FrameSyncStart: the system clock", StartedOnSystemClock(Game::Network::FrameSyncStart, 0,
		ticks));
	Check("Game::GameStartTime: the system clock", StartedOnSystemClock(static_cast<int>(Game::GameStartTime), 0,
		ticks));

	// IPXManagerClass(0x1C7, 0x22E, 0xA0, 0x20, 0x8813, 0xAA04); the
	// interface it made to ask Windows sockets is gone again.
	IPXManagerClass const & ipx = IPXManagerClass::Instance;
	Check("IPXManagerClass::Instance: the sizes", ipx.Glb_MaxPacketLen == 0x1C7 && ipx.Pvt_MaxPacketLen == 0x22E
		&& ipx.Glb_NumPackets == 0xA0 && ipx.Pvt_NumPackets == 0x20 && ipx.Ext_MaxPacketLen == 0x1C7
		&& ipx.Ext_MaxPackets == 0x20);
	Check("IPXManagerClass::Instance: socket 0x8813 swapped, product 0xAA04", ipx.Socket == 0x1388
		&& ipx.ProductID == 0xAA04);
	Check("IPXManagerClass::Instance: the timing", ipx.RetryDelta == 2 && ipx.MaxRetries == 0xFFFFFFFFu
		&& ipx.Timeout == 60 && ipx.BadConnection == -1);
	Check("IPXManagerClass::Instance: no connections, not listening", ipx.NumConnections == 0 && ipx.Listening == 0
		&& ipx.GlobalChannel == nullptr);
	Check("IPXManagerClass::Instance: sockets started (IPXStatus 1), interface deleted", ipx.IPXStatus == 1
		&& WinsockInterfaceClass::Instance == nullptr);

	NullModemClass const & modem = NullModemClass::Instance;
	Check("NullModemClass::Instance: (0x10, 0x10, 0xEC, 0x1234)", modem.NumSend == 0x10 && modem.NumReceive == 0x10
		&& modem.MaxPacketLen == 0xEC && modem.MagicNum == 0x1234 && modem.RetryDelta == 0x3C
		&& modem.MaxRetries == -1 && modem.Timeout == 0x4B0 && modem.PortHandle == -1);

	Check("Game::DropPodVoxels, Game::DropPodMotion: null", Game::DropPodVoxels == nullptr
		&& Game::DropPodMotion == nullptr);
	Check("Game::KeptResultsQueue: empty", Game::KeptResultsQueue.Count == 0 && Game::KeptResultsQueue.Capacity == 0
		&& Game::KeptResultsQueue.Items == nullptr);
	Check("SwizzleManagerClass::Instance: both lists empty, growing by 1000",
		EmptyBy(SwizzleManagerClass::Instance.Swizzles_Old, 1000)
		&& EmptyBy(SwizzleManagerClass::Instance.Swizzles_New, 1000));
	Check("AlphaLightingRemapClass::TheAllocator: no data", std::is_empty_v<AlphaLightingRemapClass::Allocator>);
	Check("Unsorted::Unknown_87F7B8: null", Unsorted::Unknown_87F7B8 == nullptr);

	static unsigned char const zeros[0x100] = {};
	Check("MixFileClass::ArchiveKey: both numbers 0, precision 0", std::memcmp(MixFileClass::ArchiveKey.Modulus,
		zeros, sizeof zeros) == 0 && std::memcmp(MixFileClass::ArchiveKey.Exponent, zeros, sizeof zeros) == 0
		&& MixFileClass::ArchiveKey.BitPrecision == 0);
	EvadeClass const & evade = EvadeClass::Instance;
	bool globalsClear = true;
	for (char flag : evade.CarryOverGlobals) {
		globalsClear = globalsClear && flag == 0;
	}
	Check("EvadeClass::Instance: as Reset makes it (difficulty 1)", globalsClear && evade.CarryOverMoney == 0
		&& evade.CarryOverTimer == 0 && evade.CarryOverDifficulty == 1 && evade.CarryOverStage == 0);
	Check("NetQueue::WaitTimings: first word -1", FreshTimings(NetQueue::WaitTimings));
	Check("NetQueue::Timings: first word -1", FreshTimings(NetQueue::Timings));
	Check("VoxelSlopeQuaternion: (0, 0, 0, 1)", Identity(VoxelSlopeQuaternion));
	Check("VoxelRampQuaternion: (0, 0, 0, 1)", Identity(VoxelRampQuaternion));
	bool missions = true;
	for (MissionControlClass const & control : MissionControlClass::Array) {
		missions = missions && control.ArrayIndex == -1 && !control.NoThreat && !control.Zombie && control.Recruitable
			&& !control.Paralyzed && control.Retaliate && control.Scatter && control.Rate == 0.016
			&& control.AARate == 0.016;
	}
	Check("MissionControlClass::Array: the 32 as constructed", missions);
	Check("SidebarClass::TabButtons: as constructed", FreshButtons(SidebarClass::TabButtons));
	Check("ShapeButtonClass::Buttons: as constructed", FreshButtons(ShapeButtonClass::Buttons));
	bool layers = true;
	for (LayerClass const & layer : LayerArray) {
		layers = layers && Empty(layer);
	}
	Check("LayerArray: five empty vectors", layers);

	Check("CommandClass::Array", Empty(CommandClass::Array));
	Check("IsometricTileClass::Array", Empty(IsometricTileClass::Array));
	Check("VoxelAnimClass::Array", Empty(VoxelAnimClass::Array));
	Check("WarheadTypeClass::Array", Empty(WarheadTypeClass::Array));
	Check("ScriptClass::Array", Empty(ScriptClass::Array));
	Check("TriggerTypeClass::Array", Empty(TriggerTypeClass::Array));
	Check("TriggerClass::Array", Empty(TriggerClass::Array));
	Check("WaveClass::Array", Empty(WaveClass::Array));
	Check("SmudgeClass::Array", Empty(SmudgeClass::Array));
	Check("TeamClass::Array", Empty(TeamClass::Array));
	Check("HouseTypeClass::Array", Empty(HouseTypeClass::Array));
	Check("TaskForceClass::Array", Empty(TaskForceClass::Array));
	Check("TeamTypeClass::Array", Empty(TeamTypeClass::Array));
	Check("ScriptTypeClass::Array", Empty(ScriptTypeClass::Array));
	Check("OverlayTypeClass::Array", Empty(OverlayTypeClass::Array));
	Check("SmudgeTypeClass::Array", Empty(SmudgeTypeClass::Array));
	Check("UnitTypeClass::Array", Empty(UnitTypeClass::Array));
	Check("VoxelAnimTypeClass::Array", Empty(VoxelAnimTypeClass::Array));
	Check("ParticleTypeClass::Array", Empty(ParticleTypeClass::Array));
	Check("SuperWeaponTypeClass::Array", Empty(SuperWeaponTypeClass::Array));
	Check("SuperClass::ShowTimers", Empty(SuperClass::ShowTimers));
	Check("PointerExpiredNotification::NotifyInvalid_A8E360.Array", Empty(PointerExpiredNotification::NotifyInvalid_A8E360.Array));
	Check("AbstractTypeClass::Array", Empty(AbstractTypeClass::Array));
	Check("ObjectTypeClass::Array", Empty(ObjectTypeClass::Array));
	Check("RadBeam::Array", Empty(RadBeam::Array));
	Check("RadSiteClass::Array", Empty(RadSiteClass::Array));
	Check("RadarEventClass::Array", Empty(RadarEventClass::Array));
	Check("ColorScheme::Array", Empty(ColorScheme::Array));
	Check("RMG::CornerUndo", Empty(RMG::CornerUndo));
	Check("Drawing::DirtyAreas", Empty(Drawing::DirtyAreas));
	Check("TActionClass::Array", Empty(TActionClass::Array));
	Check("TagClass::Array", Empty(TagClass::Array));
	Check("TagTypeClass::Array", Empty(TagTypeClass::Array));
	Check("TemporalClass::Array", Empty(TemporalClass::Array));
	Check("TEventClass::Array", Empty(TEventClass::Array));
	Check("TiberiumClass::Array", Empty(TiberiumClass::Array));
	Check("PointerExpiredNotification::NotifyInvalidObject.Array", Empty(PointerExpiredNotification::NotifyInvalidObject.Array));
	Check("PointerExpiredNotification::NotifyInvalidType.Array", Empty(PointerExpiredNotification::NotifyInvalidType.Array));
	Check("PointerExpiredNotification::NotifyInvalidTag.Array", Empty(PointerExpiredNotification::NotifyInvalidTag.Array));
	Check("PointerExpiredNotification::NotifyInvalidTrigger.Array", Empty(PointerExpiredNotification::NotifyInvalidTrigger.Array));
	Check("PointerExpiredNotification::NotifyInvalidAnim.Array", Empty(PointerExpiredNotification::NotifyInvalidAnim.Array));
	Check("PointerExpiredNotification::NotifyInvalidFactory.Array", Empty(PointerExpiredNotification::NotifyInvalidFactory.Array));
	Check("PointerExpiredNotification::NotifyInvalidActionOrEvent.Array", Empty(PointerExpiredNotification::NotifyInvalidActionOrEvent.Array));
	Check("PointerExpiredNotification::NotifyInvalidWaypoint.Array", Empty(PointerExpiredNotification::NotifyInvalidWaypoint.Array));
	Check("PointerExpiredNotification::NotifyInvalidTeam.Array", Empty(PointerExpiredNotification::NotifyInvalidTeam.Array));
	Check("PointerExpiredNotification::NotifyInvalidHouse.Array", Empty(PointerExpiredNotification::NotifyInvalidHouse.Array));
	Check("PointerExpiredNotification::NotifyInvalidNeuron.Array", Empty(PointerExpiredNotification::NotifyInvalidNeuron.Array));
	Check("DestroyedObjects", Empty(DestroyedObjects));
	Check("VeinholeMonsterClass::Array", Empty(VeinholeMonsterClass::Array));

	Check("CommandClass::Hotkeys: no table, no pairs, unsorted, no archive", Zero(CommandClass::Hotkeys));
	Check("TargetIndex: no table, no pairs, unsorted, no archive", Zero(TargetIndex));
	Check("VoxelCachePool::Instance: 4,000,000 bytes", VoxelCachePool::Instance.Size == 0x3D0900
		&& VoxelCachePool::Instance.Block != nullptr);

	static Randomizer const seeded{0u};
	Check("Randomizer::Global: seed 0", std::memcmp(&Randomizer::Global, &seeded, sizeof(Randomizer)) == 0);
	static RandomStraw const straw;
	Check("RandomStraw::CryptRandom: the generators cleared", std::memcmp(&RandomStraw::CryptRandom, &straw,
		sizeof(RandomStraw)) == 0);
	static VersionClass const version;
	Check("VersionClass::Instance: as constructed", VersionClass::Instance.Version == version.Version
		&& VersionClass::Instance.MajorVer == version.MajorVer && VersionClass::Instance.MinorVer == version.MinorVer
		&& VersionClass::Instance.MinClipVer == version.MinClipVer && VersionClass::Instance.MaxClipVer == version.MaxClipVer
		&& VersionClass::Instance.VersionInit == version.VersionInit);
	static OSVersionClass const os;
	Check("OSVersionClass::Instance: as constructed", OSVersionClass::Instance.Major == os.Major
		&& OSVersionClass::Instance.Minor == os.Minor && OSVersionClass::Instance.Build == os.Build
		&& OSVersionClass::Instance.IsWin9x == os.IsWin9x && OSVersionClass::Instance.IsWinNT == os.IsWinNT
		&& std::memcmp(OSVersionClass::Instance.ServicePack, os.ServicePack, sizeof(os.ServicePack)) == 0);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24a_initializers: all passed\n");
	return 0;
}
