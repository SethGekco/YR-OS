// The saved images of TechnoTypeClass and UnitTypeClass (wave 15b, upper
// range): not game functions. The executable writes the object's memory
// (Size() bytes) and reads it back over the object; here Pack_Image fills
// the zeroed block with each field at its offset and Unpack_Image takes
// them back (see AbstractClass::Pack_Image). Pointers travel as their
// 32-bit ids: the ones Load hands to the swizzle manager come back as ids,
// the shapes and the palette Load fetches again are left as they are. The
// lists travel after the image (Save, Load) and stay zero in it.

#include "types/technotypeclass.h"

#include "trigger/triggerimage.h"
#include "unittype/unittypeclass.h"

#include <cstring>

namespace {

using namespace TriggerImage;

static_assert(sizeof(bool) == 1 && sizeof(int) == 4 && sizeof(float) == 4 && sizeof(double) == 8);
static_assert(sizeof(CoordStruct) == 12 && sizeof(ClassID) == 16);

// 0x1C bytes a weapon: the weapon's id, the FLH, the barrel length and
// thickness, TurretLocked.
void PackWeapons(unsigned char * image, int at, WeaponStruct const (&weapons)[TechnoTypeClass::MaxWeapons])
{
	for (WeaponStruct const & weapon : weapons) {
		Put32(image, at, IdOf(weapon.WeaponType));
		std::memcpy(image + at + 0x04, &weapon.FLH, sizeof weapon.FLH);
		Put32(image, at + 0x10, static_cast<unsigned>(weapon.BarrelLength));
		Put32(image, at + 0x14, static_cast<unsigned>(weapon.BarrelThickness));
		image[at + 0x18] = weapon.TurretLocked ? 1 : 0;
		at += 0x1C;
	}
}

void UnpackWeapons(unsigned char const * image, int at, WeaponStruct (&weapons)[TechnoTypeClass::MaxWeapons])
{
	for (WeaponStruct & weapon : weapons) {
		weapon.WeaponType = FromId<WeaponTypeClass>(Get32(image, at)); // swizzled by Load
		std::memcpy(&weapon.FLH, image + at + 0x04, sizeof weapon.FLH);
		weapon.BarrelLength = static_cast<int>(Get32(image, at + 0x10));
		weapon.BarrelThickness = static_cast<int>(Get32(image, at + 0x14));
		weapon.TurretLocked = image[at + 0x18] != 0;
		at += 0x1C;
	}
}

void PackTurret(unsigned char * image, int at, TurretControl const & data)
{
	Put32(image, at, static_cast<unsigned>(data.Travel));
	Put32(image, at + 0x4, static_cast<unsigned>(data.CompressFrames));
	Put32(image, at + 0x8, static_cast<unsigned>(data.RecoverFrames));
	Put32(image, at + 0xC, static_cast<unsigned>(data.HoldFrames));
}

void UnpackTurret(unsigned char const * image, int at, TurretControl & data)
{
	data.Travel = static_cast<int>(Get32(image, at));
	data.CompressFrames = static_cast<int>(Get32(image, at + 0x4));
	data.RecoverFrames = static_cast<int>(Get32(image, at + 0x8));
	data.HoldFrames = static_cast<int>(Get32(image, at + 0xC));
}

void PackAbilities(unsigned char * image, int at, AbilitiesStruct const & abilities)
{
	for (bool const flag : abilities.Flags) {
		image[at++] = flag ? 1 : 0;
	}
}

void UnpackAbilities(unsigned char const * image, int at, AbilitiesStruct & abilities)
{
	for (bool & flag : abilities.Flags) {
		flag = image[at++] != 0;
	}
}

} // namespace

void TechnoTypeClass::Pack_Image(unsigned char * image) const
{
	ObjectTypeClass::Pack_Image(image);
	std::memcpy(image + 0x294, &WalkRate, sizeof WalkRate);
	std::memcpy(image + 0x298, &IdleRate, sizeof IdleRate);
	PackAbilities(image, 0x29C, VeteranAbilities);
	PackAbilities(image, 0x2AE, EliteAbilities);
	std::memcpy(image + 0x2C0, &SpecialThreatValue, sizeof SpecialThreatValue);
	std::memcpy(image + 0x2C8, &MyEffectivenessCoefficient, sizeof MyEffectivenessCoefficient);
	std::memcpy(image + 0x2D0, &TargetEffectivenessCoefficient, sizeof TargetEffectivenessCoefficient);
	std::memcpy(image + 0x2D8, &TargetSpecialThreatCoefficient, sizeof TargetSpecialThreatCoefficient);
	std::memcpy(image + 0x2E0, &TargetStrengthCoefficient, sizeof TargetStrengthCoefficient);
	std::memcpy(image + 0x2E8, &TargetDistanceCoefficient, sizeof TargetDistanceCoefficient);
	std::memcpy(image + 0x2F0, &ThreatAvoidanceCoefficient, sizeof ThreatAvoidanceCoefficient);
	std::memcpy(image + 0x2F8, &SlowdownDistance, sizeof SlowdownDistance);
	std::memcpy(image + 0x300, &DecelerationFactor, sizeof DecelerationFactor);
	std::memcpy(image + 0x308, &AccelerationFactor, sizeof AccelerationFactor);
	std::memcpy(image + 0x310, &CloakingSpeed, sizeof CloakingSpeed);
	std::memcpy(image + 0x34C, &Locomotor, sizeof Locomotor);
	std::memcpy(image + 0x360, &VoxelScaleX, sizeof VoxelScaleX);
	std::memcpy(image + 0x368, &VoxelScaleY, sizeof VoxelScaleY);
	std::memcpy(image + 0x370, &Weight, sizeof Weight);
	std::memcpy(image + 0x378, &PhysicalSize, sizeof PhysicalSize);
	std::memcpy(image + 0x380, &Size, sizeof Size);
	std::memcpy(image + 0x388, &SizeLimit, sizeof SizeLimit);
	image[0x390] = HoverAttack ? 1 : 0;
	std::memcpy(image + 0x394, &VHPScan, sizeof VHPScan);
	std::memcpy(image + 0x398, &unknown_int_398, sizeof unknown_int_398);
	std::memcpy(image + 0x3A0, &RollAngle, sizeof RollAngle);
	std::memcpy(image + 0x3A8, &PitchSpeed, sizeof PitchSpeed);
	std::memcpy(image + 0x3B0, &PitchAngle, sizeof PitchAngle);
	std::memcpy(image + 0x3B8, &BuildLimit, sizeof BuildLimit);
	std::memcpy(image + 0x3BC, &Category, sizeof Category);
	std::memcpy(image + 0x3C0, &unknown_3C0, sizeof unknown_3C0);
	std::memcpy(image + 0x3C8, &DeployTime, sizeof DeployTime);
	std::memcpy(image + 0x3D0, &FireAngle, sizeof FireAngle);
	std::memcpy(image + 0x3D4, &PipScale, sizeof PipScale);
	image[0x3D8] = PipsDrawForAll ? 1 : 0;
	std::memcpy(image + 0x3DC, &LeptonMindControlOffset, sizeof LeptonMindControlOffset);
	std::memcpy(image + 0x3E0, &PixelSelectionBracketDelta, sizeof PixelSelectionBracketDelta);
	std::memcpy(image + 0x3E4, &PipWrap, sizeof PipWrap);
	Put32(image, 0x404, IdOf(DeploysInto));
	Put32(image, 0x408, IdOf(UndeploysInto));
	Put32(image, 0x40C, IdOf(PowersUnit));
	image[0x410] = PoweredUnit ? 1 : 0;
	std::memcpy(image + 0x52C, &AuxSound1, sizeof AuxSound1);
	std::memcpy(image + 0x530, &AuxSound2, sizeof AuxSound2);
	std::memcpy(image + 0x534, &CreateSound, sizeof CreateSound);
	std::memcpy(image + 0x538, &DamageSound, sizeof DamageSound);
	std::memcpy(image + 0x53C, &ImpactWaterSound, sizeof ImpactWaterSound);
	std::memcpy(image + 0x540, &ImpactLandSound, sizeof ImpactLandSound);
	std::memcpy(image + 0x544, &CrashingSound, sizeof CrashingSound);
	std::memcpy(image + 0x548, &SinkingSound, sizeof SinkingSound);
	std::memcpy(image + 0x54C, &VoiceFalling, sizeof VoiceFalling);
	std::memcpy(image + 0x550, &VoiceCrashing, sizeof VoiceCrashing);
	std::memcpy(image + 0x554, &VoiceSinking, sizeof VoiceSinking);
	std::memcpy(image + 0x558, &VoiceEnter, sizeof VoiceEnter);
	std::memcpy(image + 0x55C, &VoiceCapture, sizeof VoiceCapture);
	std::memcpy(image + 0x560, &TurretRotateSound, sizeof TurretRotateSound);
	std::memcpy(image + 0x564, &EnterTransportSound, sizeof EnterTransportSound);
	std::memcpy(image + 0x568, &LeaveTransportSound, sizeof LeaveTransportSound);
	std::memcpy(image + 0x56C, &DeploySound, sizeof DeploySound);
	std::memcpy(image + 0x570, &UndeploySound, sizeof UndeploySound);
	std::memcpy(image + 0x574, &ChronoInSound, sizeof ChronoInSound);
	std::memcpy(image + 0x578, &ChronoOutSound, sizeof ChronoOutSound);
	std::memcpy(image + 0x57C, &VoiceHarvest, sizeof VoiceHarvest);
	std::memcpy(image + 0x580, &VoicePrimaryWeaponAttack, sizeof VoicePrimaryWeaponAttack);
	std::memcpy(image + 0x584, &VoicePrimaryEliteWeaponAttack, sizeof VoicePrimaryEliteWeaponAttack);
	std::memcpy(image + 0x588, &VoiceSecondaryWeaponAttack, sizeof VoiceSecondaryWeaponAttack);
	std::memcpy(image + 0x58C, &VoiceSecondaryEliteWeaponAttack, sizeof VoiceSecondaryEliteWeaponAttack);
	std::memcpy(image + 0x590, &VoiceDeploy, sizeof VoiceDeploy);
	std::memcpy(image + 0x594, &VoiceUndeploy, sizeof VoiceUndeploy);
	std::memcpy(image + 0x598, &EnterGrinderSound, sizeof EnterGrinderSound);
	std::memcpy(image + 0x59C, &LeaveGrinderSound, sizeof LeaveGrinderSound);
	std::memcpy(image + 0x5A0, &EnterBioReactorSound, sizeof EnterBioReactorSound);
	std::memcpy(image + 0x5A4, &LeaveBioReactorSound, sizeof LeaveBioReactorSound);
	std::memcpy(image + 0x5A8, &ActivateSound, sizeof ActivateSound);
	std::memcpy(image + 0x5AC, &DeactivateSound, sizeof DeactivateSound);
	std::memcpy(image + 0x5B0, &MindClearedSound, sizeof MindClearedSound);
	std::memcpy(image + 0x5B4, &MovementZone, sizeof MovementZone);
	std::memcpy(image + 0x5B8, &GuardRange, sizeof GuardRange);
	std::memcpy(image + 0x5BC, &MaxDebris, sizeof MaxDebris);
	std::memcpy(image + 0x5C0, &MinDebris, sizeof MinDebris);
	std::memcpy(image + 0x5E0, &Passengers, sizeof Passengers);
	image[0x5E4] = OpenTopped ? 1 : 0;
	std::memcpy(image + 0x5E8, &Sight, sizeof Sight);
	image[0x5EC] = ResourceGatherer ? 1 : 0;
	image[0x5ED] = ResourceDestination ? 1 : 0;
	image[0x5EE] = RevealToAll ? 1 : 0;
	image[0x5EF] = Drainable ? 1 : 0;
	std::memcpy(image + 0x5F0, &SensorsSight, sizeof SensorsSight);
	std::memcpy(image + 0x5F4, &DetectDisguiseRange, sizeof DetectDisguiseRange);
	std::memcpy(image + 0x5F8, &BombSight, sizeof BombSight);
	std::memcpy(image + 0x5FC, &LeadershipRating, sizeof LeadershipRating);
	std::memcpy(image + 0x600, &NavalTargeting, sizeof NavalTargeting);
	std::memcpy(image + 0x604, &LandTargeting, sizeof LandTargeting);
	std::memcpy(image + 0x608, &BuildTimeMultiplier, sizeof BuildTimeMultiplier);
	std::memcpy(image + 0x60C, &MindControlRingOffset, sizeof MindControlRingOffset);
	std::memcpy(image + 0x610, &Cost, sizeof Cost);
	std::memcpy(image + 0x614, &Soylent, sizeof Soylent);
	std::memcpy(image + 0x618, &FlightLevel, sizeof FlightLevel);
	std::memcpy(image + 0x61C, &AirstrikeTeam, sizeof AirstrikeTeam);
	std::memcpy(image + 0x620, &EliteAirstrikeTeam, sizeof EliteAirstrikeTeam);
	Put32(image, 0x624, IdOf(AirstrikeTeamType));
	Put32(image, 0x628, IdOf(EliteAirstrikeTeamType));
	std::memcpy(image + 0x62C, &AirstrikeRechargeTime, sizeof AirstrikeRechargeTime);
	std::memcpy(image + 0x630, &EliteAirstrikeRechargeTime, sizeof EliteAirstrikeRechargeTime);
	std::memcpy(image + 0x634, &TechLevel, sizeof TechLevel);
	std::memcpy(image + 0x670, &ThreatPosed, sizeof ThreatPosed);
	std::memcpy(image + 0x674, &Points, sizeof Points);
	std::memcpy(image + 0x678, &Speed, sizeof Speed);
	std::memcpy(image + 0x67C, &SpeedType, sizeof SpeedType);
	std::memcpy(image + 0x680, &InitialAmmo, sizeof InitialAmmo);
	std::memcpy(image + 0x684, &Ammo, sizeof Ammo);
	std::memcpy(image + 0x688, &IFVMode, sizeof IFVMode);
	std::memcpy(image + 0x68C, &AirRangeBonus, sizeof AirRangeBonus);
	image[0x690] = BerserkFriendly ? 1 : 0;
	image[0x691] = SprayAttack ? 1 : 0;
	image[0x692] = Pushy ? 1 : 0;
	image[0x693] = Natural ? 1 : 0;
	image[0x694] = Unnatural ? 1 : 0;
	image[0x695] = CloseRange ? 1 : 0;
	std::memcpy(image + 0x698, &Reload, sizeof Reload);
	std::memcpy(image + 0x69C, &EmptyReload, sizeof EmptyReload);
	std::memcpy(image + 0x6A0, &ReloadIncrement, sizeof ReloadIncrement);
	std::memcpy(image + 0x6A4, &RadialFireSegments, sizeof RadialFireSegments);
	std::memcpy(image + 0x6A8, &DeployFireWeapon, sizeof DeployFireWeapon);
	image[0x6AC] = DeployFire ? 1 : 0;
	image[0x6AD] = DeployToLand ? 1 : 0;
	image[0x6AE] = MobileFire ? 1 : 0;
	image[0x6AF] = OpportunityFire ? 1 : 0;
	image[0x6B0] = DistributedFire ? 1 : 0;
	image[0x6B1] = DamageReducesReadiness ? 1 : 0;
	std::memcpy(image + 0x6B4, &ReadinessReductionMultiplier, sizeof ReadinessReductionMultiplier);
	Put32(image, 0x6B8, IdOf(UnloadingClass));
	Put32(image, 0x6BC, IdOf(DeployingAnim));
	image[0x6C0] = AttackFriendlies ? 1 : 0;
	image[0x6C1] = AttackCursorOnFriendlies ? 1 : 0;
	std::memcpy(image + 0x6C4, &UndeployDelay, sizeof UndeployDelay);
	image[0x6C8] = PreventAttackMove ? 1 : 0;
	std::memcpy(image + 0x6CC, &OwnerFlags, sizeof OwnerFlags);
	std::memcpy(image + 0x6D0, &AIBasePlanningSide, sizeof AIBasePlanningSide);
	image[0x6D4] = StupidHunt ? 1 : 0;
	image[0x6D5] = AllowedToStartInMultiplayer ? 1 : 0;
	std::memcpy(image + 0x6D6, &CameoFile, sizeof CameoFile);
	Put32(image, 0x6F0, IdOf(Cameo));
	image[0x6F4] = CameoAllocated ? 1 : 0;
	std::memcpy(image + 0x6F5, &AltCameoFile, sizeof AltCameoFile);
	Put32(image, 0x710, IdOf(AltCameo));
	image[0x714] = AltCameoAllocated ? 1 : 0;
	std::memcpy(image + 0x718, &RotCount, sizeof RotCount);
	std::memcpy(image + 0x71C, &ROT, sizeof ROT);
	std::memcpy(image + 0x720, &TurretOffset, sizeof TurretOffset);
	image[0x724] = CanBeHidden ? 1 : 0;
	std::memcpy(image + 0x728, &Points2, sizeof Points2);
	Put32(image, 0x764, IdOf(NaturalParticleSystem));
	std::memcpy(image + 0x768, &NaturalParticleSystemLocation, sizeof NaturalParticleSystemLocation);
	Put32(image, 0x774, IdOf(RefinerySmokeParticleSystem));
	std::memcpy(image + 0x7B0, &DamageSmokeOffset, sizeof DamageSmokeOffset);
	image[0x7BC] = DamSmkOffScrnRel ? 1 : 0;
	std::memcpy(image + 0x7C0, &DestroySmokeOffset, sizeof DestroySmokeOffset);
	std::memcpy(image + 0x7CC, &RefinerySmokeOffsetOne, sizeof RefinerySmokeOffsetOne);
	std::memcpy(image + 0x7D8, &RefinerySmokeOffsetTwo, sizeof RefinerySmokeOffsetTwo);
	std::memcpy(image + 0x7E4, &RefinerySmokeOffsetThree, sizeof RefinerySmokeOffsetThree);
	std::memcpy(image + 0x7F0, &RefinerySmokeOffsetFour, sizeof RefinerySmokeOffsetFour);
	std::memcpy(image + 0x7FC, &ShadowIndex, sizeof ShadowIndex);
	std::memcpy(image + 0x800, &Storage, sizeof Storage);
	image[0x804] = TurretNotExportedOnGround ? 1 : 0;
	image[0x805] = Gunner ? 1 : 0;
	image[0x806] = HasTurretTooltips ? 1 : 0;
	std::memcpy(image + 0x808, &TurretCount, sizeof TurretCount);
	std::memcpy(image + 0x80C, &WeaponCount, sizeof WeaponCount);
	image[0x810] = IsChargeTurret ? 1 : 0;
	std::memcpy(image + 0x814, &TurretWeapon, sizeof TurretWeapon);
	std::memcpy(image + 0x85C, &AlternativeFLH, sizeof AlternativeFLH);
	PackWeapons(image, 0x898, Weapon);
	image[0xA90] = ClearAllWeapons ? 1 : 0;
	PackWeapons(image, 0xA94, EliteWeapon);
	image[0xC8C] = TypeImmune ? 1 : 0;
	image[0xC8D] = MoveToShroud ? 1 : 0;
	image[0xC8E] = Trainable ? 1 : 0;
	image[0xC8F] = DamageSparks ? 1 : 0;
	image[0xC90] = TargetLaser ? 1 : 0;
	image[0xC91] = ImmuneToVeins ? 1 : 0;
	image[0xC92] = TiberiumHeal ? 1 : 0;
	image[0xC93] = CloakStop ? 1 : 0;
	image[0xC94] = IsTrain ? 1 : 0;
	image[0xC95] = IsDropship ? 1 : 0;
	image[0xC96] = ToProtect ? 1 : 0;
	image[0xC97] = Disableable ? 1 : 0;
	image[0xC98] = Unbuildable ? 1 : 0;
	image[0xC99] = DoubleOwned ? 1 : 0;
	image[0xC9A] = Invisible ? 1 : 0;
	image[0xC9B] = RadarVisible ? 1 : 0;
	image[0xC9C] = HasPrimary ? 1 : 0;
	image[0xC9D] = Sensors ? 1 : 0;
	image[0xC9E] = Nominal ? 1 : 0;
	image[0xC9F] = DontScore ? 1 : 0;
	image[0xCA0] = DamageSelf ? 1 : 0;
	image[0xCA1] = Turret ? 1 : 0;
	image[0xCA2] = TurretRecoil ? 1 : 0;
	PackTurret(image, 0xCA4, TurretAnimData);
	image[0xCB4] = unknown_bool_CB4 ? 1 : 0;
	PackTurret(image, 0xCB8, BarrelAnimData);
	image[0xCC8] = unknown_bool_CC8 ? 1 : 0;
	image[0xCCC] = Repairable ? 1 : 0;
	image[0xCCD] = Crewed ? 1 : 0;
	image[0xCCE] = Naval ? 1 : 0;
	image[0xCCF] = Remapable ? 1 : 0;
	image[0xCD0] = Cloakable ? 1 : 0;
	image[0xCD1] = GapGenerator ? 1 : 0;
	std::memcpy(image + 0xCD2, &GapRadiusInCells, sizeof GapRadiusInCells);
	std::memcpy(image + 0xCD3, &SuperGapRadiusInCells, sizeof SuperGapRadiusInCells);
	image[0xCD4] = Teleporter ? 1 : 0;
	image[0xCD5] = IsGattling ? 1 : 0;
	std::memcpy(image + 0xCD8, &WeaponStages, sizeof WeaponStages);
	std::memcpy(image + 0xCDC, &WeaponStage, sizeof WeaponStage);
	std::memcpy(image + 0xCF4, &EliteStage, sizeof EliteStage);
	std::memcpy(image + 0xD0C, &RateUp, sizeof RateUp);
	std::memcpy(image + 0xD10, &RateDown, sizeof RateDown);
	image[0xD14] = SelfHealing ? 1 : 0;
	image[0xD15] = Explodes ? 1 : 0;
	Put32(image, 0xD18, IdOf(DeathWeapon));
	std::memcpy(image + 0xD1C, &DeathWeaponDamageModifier, sizeof DeathWeaponDamageModifier);
	image[0xD20] = NoAutoFire ? 1 : 0;
	image[0xD21] = TurretSpins ? 1 : 0;
	image[0xD22] = TiltCrashJumpjet ? 1 : 0;
	image[0xD23] = Normalized ? 1 : 0;
	image[0xD24] = ManualReload ? 1 : 0;
	image[0xD25] = VisibleLoad ? 1 : 0;
	image[0xD26] = LightningRod ? 1 : 0;
	image[0xD27] = HunterSeeker ? 1 : 0;
	image[0xD28] = Crusher ? 1 : 0;
	image[0xD29] = OmniCrusher ? 1 : 0;
	image[0xD2A] = OmniCrushResistant ? 1 : 0;
	image[0xD2B] = TiltsWhenCrushes ? 1 : 0;
	image[0xD2C] = IsSubterranean ? 1 : 0;
	image[0xD2D] = AutoCrush ? 1 : 0;
	image[0xD2E] = Bunkerable ? 1 : 0;
	image[0xD2F] = CanDisguise ? 1 : 0;
	image[0xD30] = PermaDisguise ? 1 : 0;
	image[0xD31] = DetectDisguise ? 1 : 0;
	image[0xD32] = DisguiseWhenStill ? 1 : 0;
	image[0xD33] = CanApproachTarget ? 1 : 0;
	image[0xD34] = CanRecalcApproachTarget ? 1 : 0;
	image[0xD35] = ImmuneToPsionics ? 1 : 0;
	image[0xD36] = ImmuneToPsionicWeapons ? 1 : 0;
	image[0xD37] = ImmuneToRadiation ? 1 : 0;
	image[0xD38] = Parasiteable ? 1 : 0;
	image[0xD39] = DefaultToGuardArea ? 1 : 0;
	image[0xD3A] = Warpable ? 1 : 0;
	image[0xD3B] = ImmuneToPoison ? 1 : 0;
	image[0xD3C] = ReselectIfLimboed ? 1 : 0;
	image[0xD3D] = RejoinTeamIfLimboed ? 1 : 0;
	image[0xD3E] = Slaved ? 1 : 0;
	Put32(image, 0xD40, IdOf(Enslaves));
	std::memcpy(image + 0xD44, &SlavesNumber, sizeof SlavesNumber);
	std::memcpy(image + 0xD48, &SlaveRegenRate, sizeof SlaveRegenRate);
	std::memcpy(image + 0xD4C, &SlaveReloadRate, sizeof SlaveReloadRate);
	std::memcpy(image + 0xD50, &OpenTransportWeapon, sizeof OpenTransportWeapon);
	image[0xD54] = Spawned ? 1 : 0;
	Put32(image, 0xD58, IdOf(Spawns));
	std::memcpy(image + 0xD5C, &SpawnsNumber, sizeof SpawnsNumber);
	std::memcpy(image + 0xD60, &SpawnRegenRate, sizeof SpawnRegenRate);
	std::memcpy(image + 0xD64, &SpawnReloadRate, sizeof SpawnReloadRate);
	image[0xD68] = MissileSpawn ? 1 : 0;
	image[0xD69] = Underwater ? 1 : 0;
	image[0xD6A] = BalloonHover ? 1 : 0;
	std::memcpy(image + 0xD6C, &SuppressionThreshold, sizeof SuppressionThreshold);
	std::memcpy(image + 0xD70, &JumpjetTurnRate, sizeof JumpjetTurnRate);
	std::memcpy(image + 0xD74, &JumpjetSpeed, sizeof JumpjetSpeed);
	std::memcpy(image + 0xD78, &JumpjetClimb, sizeof JumpjetClimb);
	std::memcpy(image + 0xD7C, &JumpjetCrash, sizeof JumpjetCrash);
	std::memcpy(image + 0xD80, &JumpjetHeight, sizeof JumpjetHeight);
	std::memcpy(image + 0xD84, &JumpjetAccel, sizeof JumpjetAccel);
	std::memcpy(image + 0xD88, &JumpjetWobbles, sizeof JumpjetWobbles);
	image[0xD8C] = JumpjetNoWobbles ? 1 : 0;
	std::memcpy(image + 0xD90, &JumpjetDeviation, sizeof JumpjetDeviation);
	image[0xD94] = JumpJet ? 1 : 0;
	image[0xD95] = Crashable ? 1 : 0;
	image[0xD96] = ConsideredAircraft ? 1 : 0;
	image[0xD97] = Organic ? 1 : 0;
	image[0xD98] = NoShadow ? 1 : 0;
	image[0xD99] = CanPassiveAquire ? 1 : 0;
	image[0xD9A] = CanRetaliate ? 1 : 0;
	image[0xD9B] = RequiresStolenThirdTech ? 1 : 0;
	image[0xD9C] = RequiresStolenSovietTech ? 1 : 0;
	image[0xD9D] = RequiresStolenAlliedTech ? 1 : 0;
	std::memcpy(image + 0xDA0, &RequiredHouses, sizeof RequiredHouses);
	std::memcpy(image + 0xDA4, &ForbiddenHouses, sizeof ForbiddenHouses);
	std::memcpy(image + 0xDA8, &SecretHouses, sizeof SecretHouses);
	image[0xDAC] = UseBuffer ? 1 : 0;
	std::memcpy(image + 0xDB0, &SecondSpawnOffset, sizeof SecondSpawnOffset);
	image[0xDBC] = IsSelectableCombatant ? 1 : 0;
	image[0xDBD] = Accelerates ? 1 : 0;
	image[0xDBE] = DisableVoxelCache ? 1 : 0;
	image[0xDBF] = DisableShadowCache ? 1 : 0;
	std::memcpy(image + 0xDC0, &ZFudgeCliff, sizeof ZFudgeCliff);
	std::memcpy(image + 0xDC4, &ZFudgeColumn, sizeof ZFudgeColumn);
	std::memcpy(image + 0xDC8, &ZFudgeTunnel, sizeof ZFudgeTunnel);
	std::memcpy(image + 0xDCC, &ZFudgeBridge, sizeof ZFudgeBridge);
	std::memcpy(image + 0xDD0, &PaletteFile, sizeof PaletteFile);
	Put32(image, 0xDF0, IdOf(Palette));
}

void TechnoTypeClass::Unpack_Image(unsigned char const * image)
{
	ObjectTypeClass::Unpack_Image(image);
	std::memcpy(&WalkRate, image + 0x294, sizeof WalkRate);
	std::memcpy(&IdleRate, image + 0x298, sizeof IdleRate);
	UnpackAbilities(image, 0x29C, VeteranAbilities);
	UnpackAbilities(image, 0x2AE, EliteAbilities);
	std::memcpy(&SpecialThreatValue, image + 0x2C0, sizeof SpecialThreatValue);
	std::memcpy(&MyEffectivenessCoefficient, image + 0x2C8, sizeof MyEffectivenessCoefficient);
	std::memcpy(&TargetEffectivenessCoefficient, image + 0x2D0, sizeof TargetEffectivenessCoefficient);
	std::memcpy(&TargetSpecialThreatCoefficient, image + 0x2D8, sizeof TargetSpecialThreatCoefficient);
	std::memcpy(&TargetStrengthCoefficient, image + 0x2E0, sizeof TargetStrengthCoefficient);
	std::memcpy(&TargetDistanceCoefficient, image + 0x2E8, sizeof TargetDistanceCoefficient);
	std::memcpy(&ThreatAvoidanceCoefficient, image + 0x2F0, sizeof ThreatAvoidanceCoefficient);
	std::memcpy(&SlowdownDistance, image + 0x2F8, sizeof SlowdownDistance);
	std::memcpy(&DecelerationFactor, image + 0x300, sizeof DecelerationFactor);
	std::memcpy(&AccelerationFactor, image + 0x308, sizeof AccelerationFactor);
	std::memcpy(&CloakingSpeed, image + 0x310, sizeof CloakingSpeed);
	std::memcpy(&Locomotor, image + 0x34C, sizeof Locomotor);
	std::memcpy(&VoxelScaleX, image + 0x360, sizeof VoxelScaleX);
	std::memcpy(&VoxelScaleY, image + 0x368, sizeof VoxelScaleY);
	std::memcpy(&Weight, image + 0x370, sizeof Weight);
	std::memcpy(&PhysicalSize, image + 0x378, sizeof PhysicalSize);
	std::memcpy(&Size, image + 0x380, sizeof Size);
	std::memcpy(&SizeLimit, image + 0x388, sizeof SizeLimit);
	HoverAttack = image[0x390] != 0;
	std::memcpy(&VHPScan, image + 0x394, sizeof VHPScan);
	std::memcpy(&unknown_int_398, image + 0x398, sizeof unknown_int_398);
	std::memcpy(&RollAngle, image + 0x3A0, sizeof RollAngle);
	std::memcpy(&PitchSpeed, image + 0x3A8, sizeof PitchSpeed);
	std::memcpy(&PitchAngle, image + 0x3B0, sizeof PitchAngle);
	std::memcpy(&BuildLimit, image + 0x3B8, sizeof BuildLimit);
	std::memcpy(&Category, image + 0x3BC, sizeof Category);
	std::memcpy(&unknown_3C0, image + 0x3C0, sizeof unknown_3C0);
	std::memcpy(&DeployTime, image + 0x3C8, sizeof DeployTime);
	std::memcpy(&FireAngle, image + 0x3D0, sizeof FireAngle);
	std::memcpy(&PipScale, image + 0x3D4, sizeof PipScale);
	PipsDrawForAll = image[0x3D8] != 0;
	std::memcpy(&LeptonMindControlOffset, image + 0x3DC, sizeof LeptonMindControlOffset);
	std::memcpy(&PixelSelectionBracketDelta, image + 0x3E0, sizeof PixelSelectionBracketDelta);
	std::memcpy(&PipWrap, image + 0x3E4, sizeof PipWrap);
	DeploysInto = FromId<BuildingTypeClass>(Get32(image, 0x404)); // swizzled by Load
	UndeploysInto = FromId<UnitTypeClass>(Get32(image, 0x408)); // swizzled by Load
	PowersUnit = FromId<UnitTypeClass>(Get32(image, 0x40C)); // swizzled by Load
	PoweredUnit = image[0x410] != 0;
	std::memcpy(&AuxSound1, image + 0x52C, sizeof AuxSound1);
	std::memcpy(&AuxSound2, image + 0x530, sizeof AuxSound2);
	std::memcpy(&CreateSound, image + 0x534, sizeof CreateSound);
	std::memcpy(&DamageSound, image + 0x538, sizeof DamageSound);
	std::memcpy(&ImpactWaterSound, image + 0x53C, sizeof ImpactWaterSound);
	std::memcpy(&ImpactLandSound, image + 0x540, sizeof ImpactLandSound);
	std::memcpy(&CrashingSound, image + 0x544, sizeof CrashingSound);
	std::memcpy(&SinkingSound, image + 0x548, sizeof SinkingSound);
	std::memcpy(&VoiceFalling, image + 0x54C, sizeof VoiceFalling);
	std::memcpy(&VoiceCrashing, image + 0x550, sizeof VoiceCrashing);
	std::memcpy(&VoiceSinking, image + 0x554, sizeof VoiceSinking);
	std::memcpy(&VoiceEnter, image + 0x558, sizeof VoiceEnter);
	std::memcpy(&VoiceCapture, image + 0x55C, sizeof VoiceCapture);
	std::memcpy(&TurretRotateSound, image + 0x560, sizeof TurretRotateSound);
	std::memcpy(&EnterTransportSound, image + 0x564, sizeof EnterTransportSound);
	std::memcpy(&LeaveTransportSound, image + 0x568, sizeof LeaveTransportSound);
	std::memcpy(&DeploySound, image + 0x56C, sizeof DeploySound);
	std::memcpy(&UndeploySound, image + 0x570, sizeof UndeploySound);
	std::memcpy(&ChronoInSound, image + 0x574, sizeof ChronoInSound);
	std::memcpy(&ChronoOutSound, image + 0x578, sizeof ChronoOutSound);
	std::memcpy(&VoiceHarvest, image + 0x57C, sizeof VoiceHarvest);
	std::memcpy(&VoicePrimaryWeaponAttack, image + 0x580, sizeof VoicePrimaryWeaponAttack);
	std::memcpy(&VoicePrimaryEliteWeaponAttack, image + 0x584, sizeof VoicePrimaryEliteWeaponAttack);
	std::memcpy(&VoiceSecondaryWeaponAttack, image + 0x588, sizeof VoiceSecondaryWeaponAttack);
	std::memcpy(&VoiceSecondaryEliteWeaponAttack, image + 0x58C, sizeof VoiceSecondaryEliteWeaponAttack);
	std::memcpy(&VoiceDeploy, image + 0x590, sizeof VoiceDeploy);
	std::memcpy(&VoiceUndeploy, image + 0x594, sizeof VoiceUndeploy);
	std::memcpy(&EnterGrinderSound, image + 0x598, sizeof EnterGrinderSound);
	std::memcpy(&LeaveGrinderSound, image + 0x59C, sizeof LeaveGrinderSound);
	std::memcpy(&EnterBioReactorSound, image + 0x5A0, sizeof EnterBioReactorSound);
	std::memcpy(&LeaveBioReactorSound, image + 0x5A4, sizeof LeaveBioReactorSound);
	std::memcpy(&ActivateSound, image + 0x5A8, sizeof ActivateSound);
	std::memcpy(&DeactivateSound, image + 0x5AC, sizeof DeactivateSound);
	std::memcpy(&MindClearedSound, image + 0x5B0, sizeof MindClearedSound);
	std::memcpy(&MovementZone, image + 0x5B4, sizeof MovementZone);
	std::memcpy(&GuardRange, image + 0x5B8, sizeof GuardRange);
	std::memcpy(&MaxDebris, image + 0x5BC, sizeof MaxDebris);
	std::memcpy(&MinDebris, image + 0x5C0, sizeof MinDebris);
	std::memcpy(&Passengers, image + 0x5E0, sizeof Passengers);
	OpenTopped = image[0x5E4] != 0;
	std::memcpy(&Sight, image + 0x5E8, sizeof Sight);
	ResourceGatherer = image[0x5EC] != 0;
	ResourceDestination = image[0x5ED] != 0;
	RevealToAll = image[0x5EE] != 0;
	Drainable = image[0x5EF] != 0;
	std::memcpy(&SensorsSight, image + 0x5F0, sizeof SensorsSight);
	std::memcpy(&DetectDisguiseRange, image + 0x5F4, sizeof DetectDisguiseRange);
	std::memcpy(&BombSight, image + 0x5F8, sizeof BombSight);
	std::memcpy(&LeadershipRating, image + 0x5FC, sizeof LeadershipRating);
	std::memcpy(&NavalTargeting, image + 0x600, sizeof NavalTargeting);
	std::memcpy(&LandTargeting, image + 0x604, sizeof LandTargeting);
	std::memcpy(&BuildTimeMultiplier, image + 0x608, sizeof BuildTimeMultiplier);
	std::memcpy(&MindControlRingOffset, image + 0x60C, sizeof MindControlRingOffset);
	std::memcpy(&Cost, image + 0x610, sizeof Cost);
	std::memcpy(&Soylent, image + 0x614, sizeof Soylent);
	std::memcpy(&FlightLevel, image + 0x618, sizeof FlightLevel);
	std::memcpy(&AirstrikeTeam, image + 0x61C, sizeof AirstrikeTeam);
	std::memcpy(&EliteAirstrikeTeam, image + 0x620, sizeof EliteAirstrikeTeam);
	AirstrikeTeamType = FromId<AircraftTypeClass>(Get32(image, 0x624)); // swizzled by Load
	EliteAirstrikeTeamType = FromId<AircraftTypeClass>(Get32(image, 0x628)); // swizzled by Load
	std::memcpy(&AirstrikeRechargeTime, image + 0x62C, sizeof AirstrikeRechargeTime);
	std::memcpy(&EliteAirstrikeRechargeTime, image + 0x630, sizeof EliteAirstrikeRechargeTime);
	std::memcpy(&TechLevel, image + 0x634, sizeof TechLevel);
	std::memcpy(&ThreatPosed, image + 0x670, sizeof ThreatPosed);
	std::memcpy(&Points, image + 0x674, sizeof Points);
	std::memcpy(&Speed, image + 0x678, sizeof Speed);
	std::memcpy(&SpeedType, image + 0x67C, sizeof SpeedType);
	std::memcpy(&InitialAmmo, image + 0x680, sizeof InitialAmmo);
	std::memcpy(&Ammo, image + 0x684, sizeof Ammo);
	std::memcpy(&IFVMode, image + 0x688, sizeof IFVMode);
	std::memcpy(&AirRangeBonus, image + 0x68C, sizeof AirRangeBonus);
	BerserkFriendly = image[0x690] != 0;
	SprayAttack = image[0x691] != 0;
	Pushy = image[0x692] != 0;
	Natural = image[0x693] != 0;
	Unnatural = image[0x694] != 0;
	CloseRange = image[0x695] != 0;
	std::memcpy(&Reload, image + 0x698, sizeof Reload);
	std::memcpy(&EmptyReload, image + 0x69C, sizeof EmptyReload);
	std::memcpy(&ReloadIncrement, image + 0x6A0, sizeof ReloadIncrement);
	std::memcpy(&RadialFireSegments, image + 0x6A4, sizeof RadialFireSegments);
	std::memcpy(&DeployFireWeapon, image + 0x6A8, sizeof DeployFireWeapon);
	DeployFire = image[0x6AC] != 0;
	DeployToLand = image[0x6AD] != 0;
	MobileFire = image[0x6AE] != 0;
	OpportunityFire = image[0x6AF] != 0;
	DistributedFire = image[0x6B0] != 0;
	DamageReducesReadiness = image[0x6B1] != 0;
	std::memcpy(&ReadinessReductionMultiplier, image + 0x6B4, sizeof ReadinessReductionMultiplier);
	UnloadingClass = FromId<UnitTypeClass>(Get32(image, 0x6B8)); // swizzled by Load
	DeployingAnim = FromId<AnimTypeClass>(Get32(image, 0x6BC)); // swizzled by Load
	AttackFriendlies = image[0x6C0] != 0;
	AttackCursorOnFriendlies = image[0x6C1] != 0;
	std::memcpy(&UndeployDelay, image + 0x6C4, sizeof UndeployDelay);
	PreventAttackMove = image[0x6C8] != 0;
	std::memcpy(&OwnerFlags, image + 0x6CC, sizeof OwnerFlags);
	std::memcpy(&AIBasePlanningSide, image + 0x6D0, sizeof AIBasePlanningSide);
	StupidHunt = image[0x6D4] != 0;
	AllowedToStartInMultiplayer = image[0x6D5] != 0;
	std::memcpy(&CameoFile, image + 0x6D6, sizeof CameoFile);
	// Cameo (0x6F0) is fetched again by Load
	CameoAllocated = image[0x6F4] != 0;
	std::memcpy(&AltCameoFile, image + 0x6F5, sizeof AltCameoFile);
	// AltCameo (0x710) is fetched again by Load
	AltCameoAllocated = image[0x714] != 0;
	std::memcpy(&RotCount, image + 0x718, sizeof RotCount);
	std::memcpy(&ROT, image + 0x71C, sizeof ROT);
	std::memcpy(&TurretOffset, image + 0x720, sizeof TurretOffset);
	CanBeHidden = image[0x724] != 0;
	std::memcpy(&Points2, image + 0x728, sizeof Points2);
	NaturalParticleSystem = FromId<ParticleSystemTypeClass>(Get32(image, 0x764)); // swizzled by Load
	std::memcpy(&NaturalParticleSystemLocation, image + 0x768, sizeof NaturalParticleSystemLocation);
	RefinerySmokeParticleSystem = FromId<ParticleSystemTypeClass>(Get32(image, 0x774)); // swizzled by Load
	std::memcpy(&DamageSmokeOffset, image + 0x7B0, sizeof DamageSmokeOffset);
	DamSmkOffScrnRel = image[0x7BC] != 0;
	std::memcpy(&DestroySmokeOffset, image + 0x7C0, sizeof DestroySmokeOffset);
	std::memcpy(&RefinerySmokeOffsetOne, image + 0x7CC, sizeof RefinerySmokeOffsetOne);
	std::memcpy(&RefinerySmokeOffsetTwo, image + 0x7D8, sizeof RefinerySmokeOffsetTwo);
	std::memcpy(&RefinerySmokeOffsetThree, image + 0x7E4, sizeof RefinerySmokeOffsetThree);
	std::memcpy(&RefinerySmokeOffsetFour, image + 0x7F0, sizeof RefinerySmokeOffsetFour);
	std::memcpy(&ShadowIndex, image + 0x7FC, sizeof ShadowIndex);
	std::memcpy(&Storage, image + 0x800, sizeof Storage);
	TurretNotExportedOnGround = image[0x804] != 0;
	Gunner = image[0x805] != 0;
	HasTurretTooltips = image[0x806] != 0;
	std::memcpy(&TurretCount, image + 0x808, sizeof TurretCount);
	std::memcpy(&WeaponCount, image + 0x80C, sizeof WeaponCount);
	IsChargeTurret = image[0x810] != 0;
	std::memcpy(&TurretWeapon, image + 0x814, sizeof TurretWeapon);
	std::memcpy(&AlternativeFLH, image + 0x85C, sizeof AlternativeFLH);
	UnpackWeapons(image, 0x898, Weapon);
	ClearAllWeapons = image[0xA90] != 0;
	UnpackWeapons(image, 0xA94, EliteWeapon);
	TypeImmune = image[0xC8C] != 0;
	MoveToShroud = image[0xC8D] != 0;
	Trainable = image[0xC8E] != 0;
	DamageSparks = image[0xC8F] != 0;
	TargetLaser = image[0xC90] != 0;
	ImmuneToVeins = image[0xC91] != 0;
	TiberiumHeal = image[0xC92] != 0;
	CloakStop = image[0xC93] != 0;
	IsTrain = image[0xC94] != 0;
	IsDropship = image[0xC95] != 0;
	ToProtect = image[0xC96] != 0;
	Disableable = image[0xC97] != 0;
	Unbuildable = image[0xC98] != 0;
	DoubleOwned = image[0xC99] != 0;
	Invisible = image[0xC9A] != 0;
	RadarVisible = image[0xC9B] != 0;
	HasPrimary = image[0xC9C] != 0;
	Sensors = image[0xC9D] != 0;
	Nominal = image[0xC9E] != 0;
	DontScore = image[0xC9F] != 0;
	DamageSelf = image[0xCA0] != 0;
	Turret = image[0xCA1] != 0;
	TurretRecoil = image[0xCA2] != 0;
	UnpackTurret(image, 0xCA4, TurretAnimData);
	unknown_bool_CB4 = image[0xCB4] != 0;
	UnpackTurret(image, 0xCB8, BarrelAnimData);
	unknown_bool_CC8 = image[0xCC8] != 0;
	Repairable = image[0xCCC] != 0;
	Crewed = image[0xCCD] != 0;
	Naval = image[0xCCE] != 0;
	Remapable = image[0xCCF] != 0;
	Cloakable = image[0xCD0] != 0;
	GapGenerator = image[0xCD1] != 0;
	std::memcpy(&GapRadiusInCells, image + 0xCD2, sizeof GapRadiusInCells);
	std::memcpy(&SuperGapRadiusInCells, image + 0xCD3, sizeof SuperGapRadiusInCells);
	Teleporter = image[0xCD4] != 0;
	IsGattling = image[0xCD5] != 0;
	std::memcpy(&WeaponStages, image + 0xCD8, sizeof WeaponStages);
	std::memcpy(&WeaponStage, image + 0xCDC, sizeof WeaponStage);
	std::memcpy(&EliteStage, image + 0xCF4, sizeof EliteStage);
	std::memcpy(&RateUp, image + 0xD0C, sizeof RateUp);
	std::memcpy(&RateDown, image + 0xD10, sizeof RateDown);
	SelfHealing = image[0xD14] != 0;
	Explodes = image[0xD15] != 0;
	DeathWeapon = FromId<WeaponTypeClass>(Get32(image, 0xD18)); // swizzled by Load
	std::memcpy(&DeathWeaponDamageModifier, image + 0xD1C, sizeof DeathWeaponDamageModifier);
	NoAutoFire = image[0xD20] != 0;
	TurretSpins = image[0xD21] != 0;
	TiltCrashJumpjet = image[0xD22] != 0;
	Normalized = image[0xD23] != 0;
	ManualReload = image[0xD24] != 0;
	VisibleLoad = image[0xD25] != 0;
	LightningRod = image[0xD26] != 0;
	HunterSeeker = image[0xD27] != 0;
	Crusher = image[0xD28] != 0;
	OmniCrusher = image[0xD29] != 0;
	OmniCrushResistant = image[0xD2A] != 0;
	TiltsWhenCrushes = image[0xD2B] != 0;
	IsSubterranean = image[0xD2C] != 0;
	AutoCrush = image[0xD2D] != 0;
	Bunkerable = image[0xD2E] != 0;
	CanDisguise = image[0xD2F] != 0;
	PermaDisguise = image[0xD30] != 0;
	DetectDisguise = image[0xD31] != 0;
	DisguiseWhenStill = image[0xD32] != 0;
	CanApproachTarget = image[0xD33] != 0;
	CanRecalcApproachTarget = image[0xD34] != 0;
	ImmuneToPsionics = image[0xD35] != 0;
	ImmuneToPsionicWeapons = image[0xD36] != 0;
	ImmuneToRadiation = image[0xD37] != 0;
	Parasiteable = image[0xD38] != 0;
	DefaultToGuardArea = image[0xD39] != 0;
	Warpable = image[0xD3A] != 0;
	ImmuneToPoison = image[0xD3B] != 0;
	ReselectIfLimboed = image[0xD3C] != 0;
	RejoinTeamIfLimboed = image[0xD3D] != 0;
	Slaved = image[0xD3E] != 0;
	Enslaves = FromId<InfantryTypeClass>(Get32(image, 0xD40)); // swizzled by Load
	std::memcpy(&SlavesNumber, image + 0xD44, sizeof SlavesNumber);
	std::memcpy(&SlaveRegenRate, image + 0xD48, sizeof SlaveRegenRate);
	std::memcpy(&SlaveReloadRate, image + 0xD4C, sizeof SlaveReloadRate);
	std::memcpy(&OpenTransportWeapon, image + 0xD50, sizeof OpenTransportWeapon);
	Spawned = image[0xD54] != 0;
	Spawns = FromId<AircraftTypeClass>(Get32(image, 0xD58)); // swizzled by Load
	std::memcpy(&SpawnsNumber, image + 0xD5C, sizeof SpawnsNumber);
	std::memcpy(&SpawnRegenRate, image + 0xD60, sizeof SpawnRegenRate);
	std::memcpy(&SpawnReloadRate, image + 0xD64, sizeof SpawnReloadRate);
	MissileSpawn = image[0xD68] != 0;
	Underwater = image[0xD69] != 0;
	BalloonHover = image[0xD6A] != 0;
	std::memcpy(&SuppressionThreshold, image + 0xD6C, sizeof SuppressionThreshold);
	std::memcpy(&JumpjetTurnRate, image + 0xD70, sizeof JumpjetTurnRate);
	std::memcpy(&JumpjetSpeed, image + 0xD74, sizeof JumpjetSpeed);
	std::memcpy(&JumpjetClimb, image + 0xD78, sizeof JumpjetClimb);
	std::memcpy(&JumpjetCrash, image + 0xD7C, sizeof JumpjetCrash);
	std::memcpy(&JumpjetHeight, image + 0xD80, sizeof JumpjetHeight);
	std::memcpy(&JumpjetAccel, image + 0xD84, sizeof JumpjetAccel);
	std::memcpy(&JumpjetWobbles, image + 0xD88, sizeof JumpjetWobbles);
	JumpjetNoWobbles = image[0xD8C] != 0;
	std::memcpy(&JumpjetDeviation, image + 0xD90, sizeof JumpjetDeviation);
	JumpJet = image[0xD94] != 0;
	Crashable = image[0xD95] != 0;
	ConsideredAircraft = image[0xD96] != 0;
	Organic = image[0xD97] != 0;
	NoShadow = image[0xD98] != 0;
	CanPassiveAquire = image[0xD99] != 0;
	CanRetaliate = image[0xD9A] != 0;
	RequiresStolenThirdTech = image[0xD9B] != 0;
	RequiresStolenSovietTech = image[0xD9C] != 0;
	RequiresStolenAlliedTech = image[0xD9D] != 0;
	std::memcpy(&RequiredHouses, image + 0xDA0, sizeof RequiredHouses);
	std::memcpy(&ForbiddenHouses, image + 0xDA4, sizeof ForbiddenHouses);
	std::memcpy(&SecretHouses, image + 0xDA8, sizeof SecretHouses);
	UseBuffer = image[0xDAC] != 0;
	std::memcpy(&SecondSpawnOffset, image + 0xDB0, sizeof SecondSpawnOffset);
	IsSelectableCombatant = image[0xDBC] != 0;
	Accelerates = image[0xDBD] != 0;
	DisableVoxelCache = image[0xDBE] != 0;
	DisableShadowCache = image[0xDBF] != 0;
	std::memcpy(&ZFudgeCliff, image + 0xDC0, sizeof ZFudgeCliff);
	std::memcpy(&ZFudgeColumn, image + 0xDC4, sizeof ZFudgeColumn);
	std::memcpy(&ZFudgeTunnel, image + 0xDC8, sizeof ZFudgeTunnel);
	std::memcpy(&ZFudgeBridge, image + 0xDCC, sizeof ZFudgeBridge);
	std::memcpy(&PaletteFile, image + 0xDD0, sizeof PaletteFile);
	// Palette (0xDF0) is made again by Load when PaletteFile names one.
}

void UnitTypeClass::Pack_Image(unsigned char * image) const
{
	TechnoTypeClass::Pack_Image(image);
	std::memcpy(image + 0xDF8, &ArrayIndex, sizeof ArrayIndex);
	Put32(image, 0xDFC, static_cast<unsigned>(MovementRestrictedTo));
	std::memcpy(image + 0xE00, &HalfDamageSmokeLocation, sizeof HalfDamageSmokeLocation);
	image[0xE0C] = Passive ? 1 : 0;
	image[0xE0D] = CrateGoodie ? 1 : 0;
	image[0xE0E] = Harvester ? 1 : 0;
	image[0xE0F] = Weeder ? 1 : 0;
	image[0xE10] = unknown_E10 ? 1 : 0;
	image[0xE11] = HasTurret ? 1 : 0;
	image[0xE12] = DeployToFire ? 1 : 0;
	image[0xE13] = IsSimpleDeployer ? 1 : 0;
	image[0xE14] = IsTilter ? 1 : 0;
	image[0xE15] = UseTurretShadow ? 1 : 0;
	image[0xE16] = TooBigToFitUnderBridge ? 1 : 0;
	image[0xE17] = CanBeach ? 1 : 0;
	image[0xE18] = SmallVisceroid ? 1 : 0;
	image[0xE19] = LargeVisceroid ? 1 : 0;
	image[0xE1A] = CarriesCrate ? 1 : 0;
	image[0xE1B] = NonVehicle ? 1 : 0;
	std::memcpy(image + 0xE1C, &StandingFrames, sizeof StandingFrames);
	std::memcpy(image + 0xE20, &DeathFrames, sizeof DeathFrames);
	std::memcpy(image + 0xE24, &DeathFrameRate, sizeof DeathFrameRate);
	std::memcpy(image + 0xE28, &StartStandFrame, sizeof StartStandFrame);
	std::memcpy(image + 0xE2C, &StartWalkFrame, sizeof StartWalkFrame);
	std::memcpy(image + 0xE30, &StartFiringFrame, sizeof StartFiringFrame);
	std::memcpy(image + 0xE34, &StartDeathFrame, sizeof StartDeathFrame);
	std::memcpy(image + 0xE38, &MaxDeathCounter, sizeof MaxDeathCounter);
	std::memcpy(image + 0xE3C, &Facings, sizeof Facings);
	std::memcpy(image + 0xE40, &FiringSyncFrame, sizeof FiringSyncFrame);
	std::memcpy(image + 0xE48, &BurstDelay, sizeof BurstDelay);
	Put32(image, 0xE58, IdOf(AltImage));
	std::memcpy(image + 0xE5C, &WalkFrames, sizeof WalkFrames);
	std::memcpy(image + 0xE5D, &FiringFrames, sizeof FiringFrames);
	std::memcpy(image + 0xE5E, &AltImageFile, sizeof AltImageFile);
}

void UnitTypeClass::Unpack_Image(unsigned char const * image)
{
	TechnoTypeClass::Unpack_Image(image);
	std::memcpy(&ArrayIndex, image + 0xDF8, sizeof ArrayIndex);
	MovementRestrictedTo = static_cast<LandType>(static_cast<int>(Get32(image, 0xDFC)));
	std::memcpy(&HalfDamageSmokeLocation, image + 0xE00, sizeof HalfDamageSmokeLocation);
	Passive = image[0xE0C] != 0;
	CrateGoodie = image[0xE0D] != 0;
	Harvester = image[0xE0E] != 0;
	Weeder = image[0xE0F] != 0;
	unknown_E10 = image[0xE10] != 0;
	HasTurret = image[0xE11] != 0;
	DeployToFire = image[0xE12] != 0;
	IsSimpleDeployer = image[0xE13] != 0;
	IsTilter = image[0xE14] != 0;
	UseTurretShadow = image[0xE15] != 0;
	TooBigToFitUnderBridge = image[0xE16] != 0;
	CanBeach = image[0xE17] != 0;
	SmallVisceroid = image[0xE18] != 0;
	LargeVisceroid = image[0xE19] != 0;
	CarriesCrate = image[0xE1A] != 0;
	NonVehicle = image[0xE1B] != 0;
	std::memcpy(&StandingFrames, image + 0xE1C, sizeof StandingFrames);
	std::memcpy(&DeathFrames, image + 0xE20, sizeof DeathFrames);
	std::memcpy(&DeathFrameRate, image + 0xE24, sizeof DeathFrameRate);
	std::memcpy(&StartStandFrame, image + 0xE28, sizeof StartStandFrame);
	std::memcpy(&StartWalkFrame, image + 0xE2C, sizeof StartWalkFrame);
	std::memcpy(&StartFiringFrame, image + 0xE30, sizeof StartFiringFrame);
	std::memcpy(&StartDeathFrame, image + 0xE34, sizeof StartDeathFrame);
	std::memcpy(&MaxDeathCounter, image + 0xE38, sizeof MaxDeathCounter);
	std::memcpy(&Facings, image + 0xE3C, sizeof Facings);
	std::memcpy(&FiringSyncFrame, image + 0xE40, sizeof FiringSyncFrame);
	std::memcpy(&BurstDelay, image + 0xE48, sizeof BurstDelay);
	AltImage = FromId<SHPStruct>(Get32(image, 0xE58)); // an id: Load fetches the shape again when it is not null
	std::memcpy(&WalkFrames, image + 0xE5C, sizeof WalkFrames);
	std::memcpy(&FiringFrames, image + 0xE5D, sizeof FiringFrames);
	std::memcpy(&AltImageFile, image + 0xE5E, sizeof AltImageFile);
}
