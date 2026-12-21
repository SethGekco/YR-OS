// BuildingClass::KickOutUnit (wave 18b): a building lets out an object it
// made or took in.
#include "building/buildingclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/beta2.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "types/technotypeclass.h"

namespace {

// The lepton centre of `cell` at height 0.
CoordStruct CellCentre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// The cell `coords` lie in (each coordinate over 256, toward zero).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_89c818 && cell.Y == InitialValues::g_89c81a; // the zero cell at 0x89C818
}

bool IsZeroCoords(CoordStruct const & coords)
{
	return coords.X == InitialValues::g_89c848 && coords.Y == InitialValues::g_89c84c // the zero coordinates at 0x89C848
		&& coords.Z == InitialValues::g_89c850;
}

// The direction from (fromX, fromY) toward (toX, toY) in 1/65536 turns:
// atan2(fromY - toY, toX - fromX) less a quarter turn, times -65536 / (2 pi)
// (the doubles at 0x7E2820 and 0x7E2818), truncated; the low word. The
// differences of whole numbers are exact in double, as the original's
// x87 subtractions are.
unsigned short Bearing(int fromX, int fromY, int toX, int toY)
{
	double const angle = Math::atan2(static_cast<double>(fromY) - static_cast<double>(toY),
		static_cast<double>(toX) - static_cast<double>(fromX)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian))); // 0x7C5F00
}

// The base node at `index` goes (defined after KickOutUnit, the function
// its fix is listed under).
void DropNode(HouseClass & house, int index);

CoordStruct ExitPoint(BuildingClass const & self, CellStruct const & exit, TechnoClass const * techno);
int KickOutShip(BuildingClass & self, TechnoClass * techno);

// The unit and infantry part of KickOutUnit (0x444096 .. inside 0x443C60).
int KickOutFoot(BuildingClass & self, TechnoClass * techno, CellStruct cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): none out of a factory still being
		// built.
		if (Library::Delta4::Held_In_Buildup(&self)) {
			return 1;
		}
	}
	BuildingTypeClass * type = self.Type; // +0x520
	if (!type->Hospital && !type->Armory && !type->WeaponsFactory && !self.HasFreeLink()) { // +0x16C1, +0x16C2, +0x16BD; 0x65ADC0
		return 1;
	}
	if (!type->Hospital && !type->Armory) {
		self.Owner->UpdateAIState(techno->WhatAmI());
		if (techno->WhatAmI() == AbstractType::Unit) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a naval vehicle's choice.
				if (!Library::Delta4::Naval_Done(self.Owner, techno)) {
					self.Owner->ProducingUnitTypeIndex = -1;
				}
			} else {
				self.Owner->ProducingUnitTypeIndex = -1; // +0x5650
			}
		}
		if (techno->WhatAmI() == AbstractType::Infantry) {
			self.Owner->ProducingInfantryTypeIndex = -1; // +0x5654
		}
	}
	type = self.Type;

	// A refinery's or a weeder's own harvester: a vehicle goes out two
	// steps from the building's cell (AdjacentCell 5 then 4: south-west,
	// then south) with the facing 0xA0, is turned to 0x8000 (south) and
	// harvests; anything else is scattered.
	if (type->Refinery || type->Weeder) { // +0x16BB, +0x16BC
		if (techno->WhatAmI() != AbstractType::Unit) {
			CoordStruct const zero{InitialValues::g_89c848, InitialValues::g_89c84c, InitialValues::g_89c850};
			techno->Scatter(zero, true, false); // slot 93
			return 0;
		}
		CoordStruct coords;
		CellStruct here = CellOf(*self.GetCoords(&coords));
		here.X = static_cast<short>(here.X + Unsorted::AdjacentCell[5].X); // 0x89F69C
		here.Y = static_cast<short>(here.Y + Unsorted::AdjacentCell[5].Y);
		++Unsorted::ScenarioInit;
		CellStruct const out{static_cast<short>(here.X + Unsorted::AdjacentCell[4].X), // 0x89F698
			static_cast<short>(here.Y + Unsorted::AdjacentCell[4].Y)};
		if (techno->Unlimbo(CellCentre(out), static_cast<DirType>(0xA0))) {
			// The facing's high word is a stack word the original never
			// set; zero here.
			DirStruct south;
			south.Raw = 0x8000;
			south.Padding = 0;
			techno->PrimaryFacing.SetCurrent(south); // +0x388; 0x4C9300
			techno->QueueMission(Mission::Harvest, false);
		}
		// Quirk kept: a harvester let out answers 0 (failed) as well.
		--Unsorted::ScenarioInit;
		return 0;
	}

	if constexpr (Library::Points) {
		// LIBRARY Beta2 ChronoBay, DropPodBay, ParaDropBay (NPatch SE):
		// the product let out the bay's way.
		int const bay = Library::Beta2::Kick_Out_Bay(&self, techno);
		if (bay != -1) {
			return bay;
		}
	}

	if (type->WeaponsFactory) {
		if (type->Naval) { // +0xCCE
			return KickOutShip(self, techno);
		}
		// A war factory: the product rolls out of its exit. While unloading
		// (another product is rolling out), an idle factory of the same
		// type of the owner lets it out instead (this building's Factory
		// lent to it for the call), else busy.
		techno->SetArchiveTarget(self.ArchiveTarget); // 0x70C610; +0x218
		if (self.GetCurrentMission() == Mission::Unload) { // slot 97
			int const count = self.Owner->Buildings.Count; // +0x78
			for (int i = 0; i < count; ++i) {
				BuildingClass * const other = self.Owner->Buildings.Items[i]; // +0x6C
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 (Ares 0.1): any factory of the same
					// Factory= and Naval=.
					if (!Library::Gamma1::Shares_Load(&self, other) || other == &self) {
						continue;
					}
				} else {
					if (other->Type != self.Type || other == &self) {
						continue;
					}
				}
				if (other->GetCurrentMission() == Mission::Guard && other->Factory == nullptr) { // +0x524
					FactoryClass * const factory = self.Factory;
					other->Factory = factory;
					self.Factory = nullptr;
					int const result = other->KickOutUnit(techno, CellStruct{InitialValues::g_89c818, InitialValues::g_89c81a}); // slot 64
					other->Factory = nullptr;
					self.Factory = factory;
					return result;
				}
			}
			return 1;
		}
		++Unsorted::ScenarioInit;
		CoordStruct exit;
		if (!techno->Unlimbo(*self.GetExitCoords(&exit, 0), static_cast<DirType>(0x40))) { // slot 45
			--Unsorted::ScenarioInit;
			return 0;
		}
		techno->Mark(MarkType::Up); // slot 73
		CoordStruct again;
		techno->SetLocation(*self.GetExitCoords(&again, 0));
		techno->Mark(MarkType::Down);
		self.SendCommand(RadioCommand::RequestLink, techno);
		self.SendCommand(RadioCommand::RequestTether, techno);
		self.QueueMission(Mission::Unload, false);
		--Unsorted::ScenarioInit;
		return 2;
	}

	if (type->Factory != AbstractType::InfantryType && !type->Hospital && !type->Armory && !type->Cloning) { // +0xEB8, +0x16AC
		// Any other building: out at its exit cell (FindExitCell, toward
		// `cell`), facing away from the building, and on to that cell; a
		// computer's product then guards the area of the place its house
		// sends it.
		CellStruct exit;
		self.FindExitCell(&exit, techno, cell); // slot 309
		if (IsZeroCell(exit)) {
			return 0;
		}
		CoordStruct centre;
		self.GetCoords(&centre);
		CoordStruct const out = CellCentre(exit);
		DirType const facing = static_cast<DirType>(((Bearing(centre.X, centre.Y, out.X, out.Y) >> 7) + 1) >> 1 & 0xFF);
		CoordStruct const at = ExitPoint(self, exit, techno);
		++Unsorted::ScenarioInit;
		if (!techno->Unlimbo(at, facing)) {
			--Unsorted::ScenarioInit;
			return 0;
		}
		techno->QueueMission(Mission::Move, false);
		techno->SetDestination(MapClass::Instance.GetCellAt(exit), true);
		if (!self.Owner->IsControlledByHuman()) { // 0x50B730
			techno->QueueMission(Mission::Area_Guard, false);
			CellStruct where;
			self.Owner->WhereToGo(&where, techno); // 0x500200
			bool const go = !IsZeroCell(where) && self.Type->Factory != AbstractType::None;
			techno->SetArchiveTarget(go ? MapClass::Instance.GetCellAt(where) : nullptr);
		}
		--Unsorted::ScenarioInit;
		return 2;
	}

	// Barracks, hospital, armory and cloning vat: a new soldier is copied
	// into each of the owner's cloning vats first (by a barracks); then out
	// as above. One that already has a Destination (unless a jumpjet or a
	// teleporter) keeps it as ArchiveTarget and moves to the exit cell
	// first; a computer's (or a hospital's) is sent where WhereToGo says;
	// finally it is linked and, when the link is taken, told to unload.
	techno->SetArchiveTarget(self.ArchiveTarget);
	CellStruct exit;
	self.FindExitCell(&exit, techno, CellStruct{InitialValues::g_89c818, InitialValues::g_89c81a});
	if (IsZeroCell(exit)) {
		return 0;
	}
	bool cloning = false; // Gamma 2 clones once the product is out
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Cloneable, ClonedAt (Ares 0.2).
		cloning = Library::Gamma2::Clones();
	}
	if (cloning) {
	} else if (self.Type->Factory == AbstractType::InfantryType && !self.Type->Cloning) {
		TechnoTypeClass * const made = techno->GetTechnoType(); // slot 33
		for (int i = 0; i < self.Owner->CloningVats.Count; ++i) { // +0x108
			BuildingClass * const vat = self.Owner->CloningVats.Items[i]; // +0xFC
			if constexpr (Library::Points) {
				// LIBRARY Delta6 Cloning.Powered= (Phobos 0.5).
				if (!Library::Delta6::Vat_Clones(vat)) {
					continue;
				}
			}
			ObjectClass * const copy = made->CreateObject(vat->Owner); // slot 35
			if constexpr (Library::Points) {
				// LIBRARY Delta3 InitialStrength.Cloning= (Phobos 0.3).
				Library::Delta3::Cloned_Strength(vat, copy);
			}
			vat->KickOutUnit(static_cast<TechnoClass *>(copy), CellStruct{InitialValues::g_89c818, InitialValues::g_89c81a});
			if constexpr (Library::Points) {
				// LIBRARY Beta4 fix 3 (NPatch Extended): the vat's sound.
				Library::Beta4::Clone_Sound(vat);
			}
		}
	}
	CoordStruct const out = CellCentre(exit);
	CoordStruct centre;
	self.GetCoords(&centre);
	DirType const facing = static_cast<DirType>(((Bearing(centre.X, centre.Y, out.X, out.Y) >> 7) + 1) >> 1 & 0xFF);
	CoordStruct const at = ExitPoint(self, exit, techno);
	++Unsorted::ScenarioInit;
	if (!techno->Unlimbo(at, facing)) {
		--Unsorted::ScenarioInit;
		return 0;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5): a barracks' ProductionAnim=.
		Library::Delta6::Infantry_Production_Anim(&self);
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	if (foot->Destination != nullptr && !techno->GetTechnoType()->JumpJet // +0x5A4; +0xD94
		&& !techno->GetTechnoType()->Teleporter) { // +0xCD4
		if (foot->Destination != nullptr) {
			techno->SetArchiveTarget(foot->Destination);
		}
		techno->QueueMission(Mission::Move, false);
		techno->SetDestination(MapClass::Instance.GetCellAt(exit), true);
	}
	if (!self.Owner->IsControlledByHuman() || self.Type->Hospital) {
		techno->QueueMission(Mission::Area_Guard, false);
		CellStruct where;
		self.Owner->WhereToGo(&where, techno);
		if (!IsZeroCell(where) && self.Type->Factory != AbstractType::None) {
			techno->SetArchiveTarget(MapClass::Instance.GetCellAt(where));
			foot->QueueNavigationList(MapClass::Instance.GetCellAt(where)); // 0x4DA0E0
		} else {
			techno->SetArchiveTarget(nullptr);
		}
	}
	if (self.SendCommand(RadioCommand::RequestLink, techno) == RadioCommand::AnswerPositive) {
		self.SendCommand(RadioCommand::RequestUnload, techno);
	}
	--Unsorted::ScenarioInit;
	return 2;
}

// Where a product let out at `exit` appears (inside 0x443C60): the centre of
// the building's own cell next to the exit cell (each coordinate one step
// back toward the foundation when the exit lies past its far side or
// before its near side), moved by the type's ExitCoord when a GDI barracks'
// exit is cell (1, 2), a Nod barracks' (2, 2) or a Yuri barracks' (2, 1)
// of the foundation.
CoordStruct ExitPoint(BuildingClass const & self, CellStruct const & exit, TechnoClass const * techno)
{
	CellStruct corner;
	self.GetMapCoords(&corner); // slot 110
	int const cornerX = corner.X;
	int const cornerY = corner.Y;
	short x = exit.X;
	if (exit.X >= cornerX + self.Type->GetFoundationWidth()) { // 0x45EC90
		--x;
	} else if (exit.X < corner.X) {
		++x;
	}
	short y = exit.Y;
	if (exit.Y >= cornerY + self.Type->GetFoundationHeight(false)) { // 0x45ECA0
		--y;
	} else if (exit.Y < corner.Y) {
		++y;
	}
	CoordStruct at = CellCentre(CellStruct{x, y});
	BuildingTypeClass const * const type = self.Type;
	auto shift = [&]() {
		at.X += type->ExitCoord.X; // +0xEC8
		at.Y += type->ExitCoord.Y;
		at.Z += type->ExitCoord.Z;
	};
	// LIBRARY Delta6 BarracksExitCell= (Phobos 0.5): ExitCoord= at that
	// cell instead.
	int exitX = 0;
	int exitY = 0;
	if (Library::Points && Library::Delta6::Barracks_Exit(&self, techno, &exitX, &exitY)) {
		if (exit.X == cornerX + exitX && exit.Y == cornerY + exitY) {
			shift();
		}
		return at;
	}
	if (type->GDIBarracks && exit.X == cornerX + 1 && exit.Y == cornerY + 2) { // +0x16E4
		shift();
	}
	if (type->NODBarracks && exit.X == cornerX + 2 && exit.Y == cornerY + 2) { // +0x16E5
		shift();
	}
	if (type->YuriBarracks && exit.X == cornerX + 2 && exit.Y == cornerY + 1) { // +0x16E6
		shift();
	}
	return at;
}

// A shipyard's product (inside 0x443C60): with a target to go for, the
// first cell from the building's cell toward the target (in eighths) off
// the building, if it is open water nobody stands on within the usable
// area; else a free cell near the building for its speed. Out there facing
// east, then moved onto the cell's own coordinates.
int KickOutShip(BuildingClass & self, TechnoClass * techno)
{
	if (!self.HasAnyLink()) { // 0x65AE30
		self.QueueMission(Mission::Unload, false);
	}
	CoordStruct coords;
	CellStruct place = CellOf(*self.GetCoords(&coords));
	if (self.ArchiveTarget != nullptr) {
		CoordStruct theirs;
		CellStruct const target = CellOf(*self.ArchiveTarget->GetCoords(&theirs));
		CellStruct corner;
		self.GetMapCoords(&corner);
		unsigned short const raw = Bearing(corner.X, corner.Y, target.X, target.Y);
		int const direction = ((raw >> 12) + 1) >> 1 & 7;
		while (MapClass::Instance.GetCellAt(place)->GetBuilding() == &self) { // 0x47C520
			place.X = static_cast<short>(place.X + Unsorted::AdjacentCell[direction].X); // 0x89F688
			place.Y = static_cast<short>(place.Y + Unsorted::AdjacentCell[direction].Y);
		}
	}
	bool open = false;
	if (self.ArchiveTarget != nullptr && MapClass::Instance.GetCellAt(place)->Land == LandType::Water) { // +0xEC
		Point2D const origin{0, 0};
		open = MapClass::Instance.GetCellAt(place)->FindTechnoNearestTo(origin, false, nullptr) == nullptr // 0x47C3D0
			&& MapClass::Instance.IsWithinUsableArea(place, true); // 0x578460
	}
	if (!open) {
		CellStruct const nowhere{0, 0};
		CoordStruct here;
		CellStruct const from = CellOf(*self.GetCoords(&here));
		MapClass::Instance.NearByLocation(place, from, techno->GetTechnoType()->SpeedType, -1, MovementZone::Normal,
			false, 1, 1, false, false, false, true, nowhere, false, false); // 0x56DC20; +0x67C
	}
	CoordStruct at;
	MapClass::Instance.GetCellAt(place)->GetCoords(&at); // slot 18
	if (!techno->Unlimbo(at, static_cast<DirType>(0x40))) {
		return 0;
	}
	if (self.ArchiveTarget != nullptr) {
		techno->SetDestination(self.ArchiveTarget, true);
		techno->QueueMission(Mission::Move, false);
	}
	techno->Mark(MarkType::Up);
	CoordStruct cellCoords;
	techno->SetLocation(*MapClass::Instance.GetCellAt(place)->GetCellCoords(&cellCoords)); // 0x480A30
	techno->Mark(MarkType::Down);
	return 2;
}

// A building of the computer's base plan (defined after KickOutUnit, the
// function its fix is listed under).
int KickOutBuilding(BuildingClass & self, BuildingClass * building);

} // namespace

// gamemd 0x443C60 BuildingClass::KickOutUnit(TechnoClass *, CellStruct)
int BuildingClass::KickOutUnit(TechnoClass * techno, CellStruct cell)
{
	if (techno == nullptr) {
		return 0;
	}
	techno->IsInPlayfield = true; // +0x3D5
	AircraftClass * const aircraft = techno->WhatAmI() == AbstractType::Aircraft ? static_cast<AircraftClass *>(techno)
																				 : nullptr; // slot 11
	switch (techno->WhatAmI()) {
	case AbstractType::Aircraft: {
		Owner->UpdateAIState(AbstractType::Aircraft); // +0x21C; 0x509700
		Owner->ProducingAircraftTypeIndex = -1;      // +0x5658
		bool pad = HasFreeLink(aircraft);            // 0x65ADF0
		if (!pad && Owner->IonSensitivesShouldBeOffline() && !aircraft->Type->AirportBound) { // 0x53A130; +0x6C4, +0xE0D
			pad = true;
		}
		if (!pad) {
			if (aircraft->Type->AirportBound) {
				return 0;
			}
			// No free dock: the aircraft comes in from the side of the
			// visible map nearer to the building, at a random place along it
			// (in 16-bit cell arithmetic, as the original).
			MapClass & map = MapClass::Instance;
			short const left = static_cast<short>(map.VisibleRect.X); // 0x87F8E4
			short const top = static_cast<short>(map.VisibleRect.Y);  // 0x87F8E8
			short const width = static_cast<short>(map.MapRect.Width); // 0x87F8DC
			CellStruct const corner{static_cast<short>(left + 1 + top), static_cast<short>(width - left + top)};
			CoordStruct coords;
			CellStruct const here = CellOf(*GetCoords(&coords)); // slot 18
			int const across = static_cast<short>(here.X - corner.X) - static_cast<short>(here.Y - corner.Y);
			CellStruct start;
			if (across > map.VisibleRect.Width) { // 0x87F8EC
				short const span = static_cast<short>(map.VisibleRect.Width);
				start = CellStruct{static_cast<short>(corner.X - 1 + span), static_cast<short>(corner.Y - span)};
			} else {
				start = CellStruct{static_cast<short>(corner.X - 1), corner.Y};
			}
			int const step = ScenarioClass::Instance->Random.RandomRanged(0, map.VisibleRect.Height); // 0xA8B230, +0x218; 0x87F8F0
			start.X = static_cast<short>(start.X + step);
			start.Y = static_cast<short>(start.Y + step);
			CoordStruct const at = CellCentre(start);
			++Unsorted::ScenarioInit; // 0xA8E7AC
			if (!aircraft->Unlimbo(at, DirType::North)) { // slot 54
				--Unsorted::ScenarioInit;
				return 0;
			}
			if (ArchiveTarget != nullptr) { // +0x218
				aircraft->SetDestination(ArchiveTarget, true); // slot 288
			} else {
				CellStruct nearby;
				aircraft->NearbyLocation(&nearby, this); // 0x703590
				aircraft->SetDestination(IsZeroCell(nearby) ? nullptr : MapClass::Instance.GetCellAt(nearby), true);
			}
			aircraft->ForceMission(Mission::Move); // slot 124
			--Unsorted::ScenarioInit;
			return 2;
		}
		// A free dock (or an ion storm keeping a free aircraft off the
		// pads): on the ground.
		aircraft->SetZ(0); // 0x5F6060
		++Unsorted::ScenarioInit;
		if (Owner->IonSensitivesShouldBeOffline()) {
			// Next to the building instead of on it.
			CellStruct nearby;
			CoordStruct const at = CellCentre(*aircraft->NearbyLocation(&nearby, this));
			if (!aircraft->Unlimbo(at, static_cast<DirType>(AircraftClass::GetPoseDir()))) { // 0x417FD0
				--Unsorted::ScenarioInit;
				return 0;
			}
			--Unsorted::ScenarioInit;
			return 2;
		}
		DirType const pose = static_cast<DirType>(AircraftClass::GetPoseDir());
		CoordStruct dock;
		if (!aircraft->Unlimbo(*GetDockCoords(&dock, aircraft), pose)) { // slot 42
			--Unsorted::ScenarioInit;
			return 0;
		}
		SendCommand(RadioCommand::RequestLink, aircraft);   // slot 158
		SendCommand(RadioCommand::RequestTether, aircraft);
		CoordStruct again;
		aircraft->SetLocation(*GetDockCoords(&again, aircraft)); // slot 109
		aircraft->DockNowHeadingTo = this;                      // +0x6CC
		if (ArchiveTarget != nullptr && !aircraft->Type->AirportBound) {
			aircraft->SetDestination(ArchiveTarget, true);
			aircraft->QueueMission(Mission::Move, false); // slot 122
		}
		--Unsorted::ScenarioInit;
		return 2;
	}

	case AbstractType::Unit:
	case AbstractType::Infantry: {
		int const result = KickOutFoot(*this, techno, cell);
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 cloning (Ares 0.2): the product's clones.
			Library::Gamma2::Cloned(this, techno, result);
		}
		return result;
	}

	case AbstractType::Building:
		return KickOutBuilding(*this, static_cast<BuildingClass *>(techno));

	default:
		return 0;
	}
}

namespace {

// A building of the computer's base plan (inside 0x443C60): placed at its
// node's cell, or at a place the house finds (an upgrade on the building
// it upgrades); the node is updated, dropped or given up as the placement
// goes.
int KickOutBuilding(BuildingClass & self, BuildingClass * building)
{
	if (self.Owner->IsControlledByHuman()) {
		return 0;
	}
	self.Owner->UpdateAIState(AbstractType::Building);
	self.Owner->ProducingBuildingTypeIndex = -1; // +0x564C
	BaseNodeClass * const node = self.Owner->Base.NextBuildable(building->Type->ArrayIndex); // +0x5700; 0x42EB20; +0xDF8
	BuildingTypeClass * const type = building->Type;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [AI] AIForbidConYard= (Phobos 0.5): a yard is
		// not put down; its node goes (the factory gives it up).
		if (Library::Delta6::Yard_Refused(self.Owner, type)) {
			if (node != nullptr) {
				DropNode(*self.Owner, self.Owner->Base.BaseNodes.GetItemIndex(node));
			}
			return 0;
		}
	}
	bool const upgrade = type->PowersUpBuilding[0] != '\0'; // +0xE88
	CoordStruct at{0, 0, 0};
	if (node != nullptr && (node->MapCoords.X != 0 || node->MapCoords.Y != 0)) {
		if (!upgrade && !self.Owner->IsNearBaseSpacer(type, node->MapCoords)) { // 0x50B760
			CellStruct found;
			at = CellCentre(*self.Owner->FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, -1)); // 0x5060B0, 0x505F80
			if (IsZeroCoords(at)) {
				return 0;
			}
			node->MapCoords = CellOf(at);
		} else {
			at = CellCentre(node->MapCoords);
		}
	} else {
		if (!upgrade) {
			CellStruct found;
			at = CellCentre(*self.Owner->FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, -1));
		} else {
			CellStruct found;
			self.Owner->FindUpgradeCell(&found, type); // 0x506B90
			if (!IsZeroCell(found)) {
				at = CellCentre(found);
			}
		}
		if (node != nullptr && !IsZeroCoords(at)) {
			node->MapCoords = CellOf(at);
		}
	}

	if (IsZeroCoords(at)) {
		// Nowhere: an upgrade whose node is the next one to build drops it.
		if (upgrade && self.Owner->Base.NextBuildable(-1) == node) {
			DropNode(*self.Owner, self.Owner->Base.NextBuildableIndex(-1)); // 0x42EB50
		}
		return 0;
	}

	CellStruct const place = CellOf(at);
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [AI] AICleanWallNode= (Phobos 0.5): a wall with
		// no ProtectWithWall building of the house around is not put down;
		// its node goes.
		if (Library::Delta6::Wall_Refused(self.Owner, type, place)) {
			if (node != nullptr) {
				DropNode(*self.Owner, self.Owner->Base.BaseNodes.GetItemIndex(node));
			}
			return 0;
		}
	}
	int const flush = static_cast<BuildingTypeClass *>(building->GetType())->FlushForPlacement(&place, self.Owner); // slot 34; 0x45EE70
	if (flush == 1) {
		// Something stood in the way and was told to leave: busy. A node
		// that failed too often in a multiplayer game goes.
		int const failures = self.Owner->Base.FailedToPlaceNode(node); // 0x42F380
		if (SessionClass::Instance.GameMode != 0 && failures > RulesClass::Instance->MaximumBuildingPlacementFailures // 0xA8B238; +0xE48
			&& node != nullptr) {
			DropNode(*self.Owner, self.Owner->Base.BaseNodes.GetItemIndex(node)); // slot 5 of the vector
		}
		return 1;
	}
	if (flush != 0 && flush != 2) {
		return 0;
	}
	// LIBRARY Delta6 BuildingStartFacing=, StartFacing= (Phobos 0.5).
	if (flush == 0
		&& building->Unlimbo(at, Library::Points ? Library::Delta6::Building_Facing(building, DirType::North) : DirType::North)) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): the factory hears the
			// production is over, as a human's placement tells it
			// (HouseClass's PLACE): a construction yard's ProductionAnim.
			if (Library::Delta6::In_Series()) {
				building->SendCommand(RadioCommand::RequestEndProduction, &self); // slot 158
			}
		}
		if (building->SlaveManager != nullptr) { // +0x2D8
			building->SlaveManager->Deploy2(); // 0x6B0D60
		}
		if (node != nullptr && building->Type->ArrayIndex == self.Owner->ProducingBuildingTypeIndex) {
			self.Owner->ProducingBuildingTypeIndex = -1;
		}
		if (building->CurrentMission == Mission::None && building->QueuedMission == Mission::Construction) { // +0xAC, +0xB4
			building->NextMission(); // slot 123
		}
		if (building->WhatAmI() == AbstractType::Building) {
			if (building->Type->FirestormWall) { // +0x16C0
				MapClass::BuildingToFirestormWall(place, self.Owner, building->Type); // 0x588570
			} else if (building->Type->ToOverlay != nullptr && building->Type->ToOverlay->Wall) { // +0xE54; +0x2A8
				MapClass::BuildingToWall(place, self.Owner, building->Type); // 0x588750
			}
		}
		bool tower = building->Type == RulesClass::Instance->WallTower; // +0x87C
		if constexpr (Fixes::Enabled) {
			// FIX WallTowerNoNode: the executable asks the node list the
			// index of a null node (slot 5: the null pointer less the list,
			// a garbage index) and reads the nodes from there (a fault at
			// about address 0x10); this skips the search without a node.
			tower = tower && node != nullptr;
		}
		if (tower) {
			// A wall tower takes the place of the next base defence node.
			DynamicVectorClass<BaseNodeClass> & nodes = self.Owner->Base.BaseNodes;
			int const count = nodes.Count; // +0x5714
			for (int i = nodes.GetItemIndex(node) + 1; i < count; ++i) {
				BaseNodeClass & next = nodes.Items[i]; // +0x5708
				if (next.BuildingTypeIndex >= 0 && BuildingTypeClass::Array.Items[next.BuildingTypeIndex]->IsBaseDefense) { // 0xA83C6C; +0x1706
					next.MapCoords = CellOf(building->Location); // +0x9C
					return 2;
				}
			}
		}
		return 2;
	}

	// Not placed: the node's cell is forgotten (every node at that cell
	// back to the zero cell), or a wall or gate node goes.
	if (node == nullptr) {
		return 0;
	}
	int const index = self.Owner->Base.BaseNodes.GetItemIndex(node);
	BuildingTypeClass const * const planned = BuildingTypeClass::Array.Items[node->BuildingTypeIndex];
	if (!planned->Wall && !planned->Gate) { // +0x1571, +0x16B7
		DynamicVectorClass<BaseNodeClass> & nodes = self.Owner->Base.BaseNodes;
		for (int i = 0; i < nodes.Count; ++i) {
			if (nodes.Items[i].MapCoords.X == place.X && nodes.Items[i].MapCoords.Y == place.Y) {
				nodes.Items[i].MapCoords = CellStruct{0, 0};
			}
		}
		return 0;
	}
	DropNode(*self.Owner, index);
	return 0;
}

// The base node at `index` goes (DynamicVectorClass<BaseNodeClass>::
// RemoveItem, inlined: only the upper bound is checked). For the index -1
// (NextBuildableIndex finding nothing, or a node not in the list) the count
// is lowered and every node moved down one place, the first onto the 16
// bytes before the list (memory-unsafe): the first node is gone. With no
// nodes the count is left at -1, which later writes before the list.
void DropNode(HouseClass & house, int index)
{
	DynamicVectorClass<BaseNodeClass> & nodes = house.Base.BaseNodes; // +0x5704
	if constexpr (Fixes::Enabled) {
		// FIX DropNodeBelowList: the executable takes an index of -1 (no
		// node found) through RemoveItem's upper-bound-only check, writing
		// the first node 16 bytes before the list or, with no nodes,
		// leaving the count at -1; this drops the first node, if any, and
		// leaves an empty list alone.
		if (index < 0) {
			if (nodes.Count > 0) {
				nodes.RemoveItem(0);
			}
			return;
		}
	}
	if (index < nodes.Count) { // +0x5714
		--nodes.Count;
		for (int i = index; i < nodes.Count; ++i) {
			nodes.Items[i] = nodes.Items[i + 1]; // +0x5708, 16 bytes each
		}
	}
}

} // namespace
