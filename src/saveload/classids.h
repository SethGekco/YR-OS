#pragma once

#include "core/basicstructures.h"

// The executable's class and interface ids: one copy each, in a table at
// 0x7E9510..0x7E9B00 that GetClassID, the class factories' registration
// (0x6BEE40..) and the locomotor checks read. The class objects' ids are
// named by their class, less the word Class.
namespace ClassIds {
extern ClassID const TypeLibrary; // 0x7E9510 {B45A4A80-86DA-11D1-B706-00A024DDAFD1}, the type library's
extern ClassID const Application; // 0x7E9520 {B45A4A81-86DA-11D1-B706-00A024DDAFD1}, the automation application's (TiberianSun.Application)
extern ClassID const CStream; // 0x7E9540 {B48FA168-646F-11D2-9B74-00104B972FE8}
extern ClassID const HouseConnectionPoint; // 0x7E9550 {56272740-89BB-11D1-B707-00A024DDAFD1}, the house connection point's interface
extern ClassID const House; // 0x7E9560 {D9D4A910-87C6-11D1-B707-00A024DDAFD1}
extern ClassID const SuperWeaponType; // 0x7E9570 {0CF2BCE7-36E4-11D2-B8D8-006008C809ED}
extern ClassID const Super; // 0x7E9580 {D7F754C6-391C-11D2-9B64-00104B972FE8}
extern ClassID const UnitType; // 0x7E9590 {DCBD42EA-0546-11D2-ACA4-006008055BB5}
extern ClassID const InfantryType; // 0x7E95A0 {AE8B33D8-061C-11D2-ACA4-006008055BB5}
extern ClassID const AircraftType; // 0x7E95B0 {AE8B33D9-061C-11D2-ACA4-006008055BB5}
extern ClassID const BuildingType; // 0x7E95C0 {AE8B33DB-061C-11D2-ACA4-006008055BB5}
extern ClassID const BulletType; // 0x7E95D0 {5AF2CE77-0634-11D2-ACA4-006008055BB5}
extern ClassID const TerrainType; // 0x7E95E0 {5AF2CE7B-0634-11D2-ACA4-006008055BB5}
extern ClassID const IsometricTileType; // 0x7E95F0 {5AF2CE7A-0634-11D2-ACA4-006008055BB5}
extern ClassID const OverlayType; // 0x7E9600 {5AF2CE79-0634-11D2-ACA4-006008055BB5}
extern ClassID const SmudgeType; // 0x7E9610 {5AF2CE78-0634-11D2-ACA4-006008055BB5}
extern ClassID const AnimType; // 0x7E9620 {AE8B33DA-061C-11D2-ACA4-006008055BB5}
extern ClassID const HouseType; // 0x7E9630 {1DD43928-046B-11D2-ACA4-006008055BB5}
extern ClassID const IsometricTile; // 0x7E9640 {0E272DC0-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const VoxelAnim; // 0x7E9650 {0E272DC1-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Aircraft; // 0x7E9660 {0E272DC2-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Anim; // 0x7E9670 {0E272DC3-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Infantry; // 0x7E9680 {0E272DC4-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Smudge; // 0x7E9690 {0E272DC5-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Building; // 0x7E96A0 {0E272DC6-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Overlay; // 0x7E96B0 {0E272DC7-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const ParticleSystem; // 0x7E96C0 {0E272DC8-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const ParticleSystemType; // 0x7E96D0 {703E044A-0FB1-11D2-8172-006008055BB5}
extern ClassID const Bullet; // 0x7E96E0 {0E272DC9-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Unit; // 0x7E96F0 {0E272DCA-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Particle; // 0x7E9700 {0E272DCC-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const ParticleType; // 0x7E9710 {703E044B-0FB1-11D2-8172-006008055BB5}
extern ClassID const Wave; // 0x7E9720 {0E272DCD-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const BuildingLight; // 0x7E9730 {54822258-D8A8-11D1-B462-006097C6A979}
extern ClassID const Terrain; // 0x7E9740 {0E272DCE-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const Tube; // 0x7E9750 {0B4CA41C-B3A7-11D1-B457-006097C6A979}
extern ClassID const Team; // 0x7E9760 {0E272DCF-9C0F-11D1-B709-00A024DDAFD1}
extern ClassID const TaskForce; // 0x7E9770 {61DE341E-0774-11D2-ACA5-006008055BB5}
extern ClassID const TeamType; // 0x7E9780 {D1DBA64E-0778-11D2-ACA5-006008055BB5}
extern ClassID const VoxelAnimType; // 0x7E9790 {2EBB6D66-0D4D-11D2-8172-006008055BB5}
extern ClassID const Script; // 0x7E97A0 {42F3A646-0789-11D2-ACA5-006008055BB5}
extern ClassID const ScriptType; // 0x7E97B0 {42F3A647-0789-11D2-ACA5-006008055BB5}
extern ClassID const Tag; // 0x7E97C0 {54F6E432-09ED-11D2-ACA5-006008055BB5}
extern ClassID const TagType; // 0x7E97D0 {54F6E433-09ED-11D2-ACA5-006008055BB5}
extern ClassID const Trigger; // 0x7E97E0 {C02D1590-0A2A-11D2-ACA7-006008055BB5}
extern ClassID const TriggerType; // 0x7E97F0 {C02D1591-0A2A-11D2-ACA7-006008055BB5}
extern ClassID const TAction; // 0x7E9800 {4F0EC392-0A55-11D2-ACA7-006008055BB5}
extern ClassID const TEvent; // 0x7E9810 {4F0EC393-0A55-11D2-ACA7-006008055BB5}
extern ClassID const Factory; // 0x7E9820 {34ECD9A8-0AB0-11D2-ACA7-006008055BB5}
extern ClassID const WeaponType; // 0x7E9830 {9FD219CA-0F7B-11D2-8172-006008055BB5}
extern ClassID const WarheadType; // 0x7E9840 {A8C54DA4-0F7B-11D2-8172-006008055BB5}
extern ClassID const WaypointPath; // 0x7E9850 {F73125BA-1054-11D2-8172-006008055BB5}
extern ClassID const SpawnManager; // 0x7E9860 {0679E981-AD9D-11D3-BE16-00104B62A16C}
extern ClassID const SlaveManager; // 0x7E9870 {335AAFE4-2DA6-11D5-BE22-00104B62A16C}
extern ClassID const CaptureManager; // 0x7E9880 {0679E982-AD9D-11D3-BE16-00104B62A16C}
extern ClassID const DiskLaser; // 0x7E9890 {5230C9A8-846A-47EC-BDA2-7E95445E1D49}
extern ClassID const Parasite; // 0x7E98A0 {1D016B81-B24B-11D3-BE16-00104B62A16C}
extern ClassID const Bomb; // 0x7E98B0 {0679E983-AD9D-11D3-BE16-00104B62A16C}
extern ClassID const RadSite; // 0x7E98C0 {4104D740-D507-11D3-8C38-00A0C933BE44}
extern ClassID const Temporal; // 0x7E98D0 {94112424-E403-11D3-8E6E-005004AAB2FB}
extern ClassID const Airstrike; // 0x7E98E0 {70DE3921-1E26-11D5-8F95-00A024834B9C}
extern ClassID const LightSource; // 0x7E98F0 {6F9C48F0-1207-11D2-8174-006008055BB5}
extern ClassID const Campaign; // 0x7E9900 {FFDAC848-1517-11D2-8175-006008055BB5}
extern ClassID const Side; // 0x7E9910 {C53DD372-151E-11D2-8175-006008055BB5}
extern ClassID const Tiberium; // 0x7E9920 {C53DD373-151E-11D2-8175-006008055BB5}
extern ClassID const Cell; // 0x7E9930 {C1BF99CE-1A8C-11D2-8175-006008055BB5}
extern ClassID const EMPulse; // 0x7E9940 {B825CB22-200E-11D2-9FA9-0060089AD458}
extern ClassID const Tactical; // 0x7E9950 {CF56B38A-240D-11D2-817C-006008055BB5}
extern ClassID const AITriggerType; // 0x7E9960 {BA093524-4CF4-11D2-BC26-00104B8FB04D}
extern ClassID const Neuron; // 0x7E9980 {241AB316-4CF5-11D2-BC26-00104B8FB04D}
extern ClassID const FoggedObject; // 0x7E9990 {1C470B0E-69D7-11D2-B8F2-006008C809ED}
extern ClassID const AlphaShape; // 0x7E99A0 {623C7584-74E7-11D2-B8F5-006008C809ED}
extern ClassID const VeinholeMonster; // 0x7E99B0 {5192D06A-C632-11D2-B90B-006008C809ED}
extern ClassID const DriveLocomotion; // 0x7E9A30 {4A582741-9839-11D1-B709-00A024DDAFD1}
extern ClassID const HoverLocomotion; // 0x7E9A40 {4A582742-9839-11D1-B709-00A024DDAFD1}
extern ClassID const TunnelLocomotion; // 0x7E9A50 {4A582743-9839-11D1-B709-00A024DDAFD1}
extern ClassID const WalkLocomotion; // 0x7E9A60 {4A582744-9839-11D1-B709-00A024DDAFD1}
extern ClassID const DropPodLocomotion; // 0x7E9A70 {4A582745-9839-11D1-B709-00A024DDAFD1}
extern ClassID const FlyLocomotion; // 0x7E9A80 {4A582746-9839-11D1-B709-00A024DDAFD1}
extern ClassID const TeleportLocomotion; // 0x7E9A90 {4A582747-9839-11D1-B709-00A024DDAFD1}
extern ClassID const MechLocomotion; // 0x7E9AA0 {55D141B8-DB94-11D1-AC98-006008055BB5}
extern ClassID const ShipLocomotion; // 0x7E9AB0 {2BEA74E1-7CCA-11D3-BE14-00104B62A16C}
extern ClassID const JumpjetLocomotion; // 0x7E9AC0 {92612C46-F71F-11D1-AC9F-006008055BB5}
extern ClassID const RocketLocomotion; // 0x7E9AD0 {B7B49766-E576-11D3-9BD9-00104B972FE8}
extern ClassID const IRTTITypeInfo; // 0x7E9AE0 {170DAC82-12E4-11D2-8175-006008055BB5}, IRTTITypeInfo
extern ClassID const IAIHouse; // 0x7E9AF0 {96F02EC4-6FE8-11D1-B6FD-00A024DDAFD1}, IAIHouse
extern ClassID const IPublicHouse; // 0x7E9B00 {CAACF210-86E3-11D1-B706-00A024DDAFD1}, IPublicHouse
} // namespace ClassIds
