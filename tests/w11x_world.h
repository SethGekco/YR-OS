#pragma once

// Shared by the wave 11a trigger-action tests (tests/w11x_*): the map,
// rules, scenario and view of w10a_world.h, three houses with a trigger and
// two tags, and a recorder on every forwarding seam of
// pending/seams_execute.h still open (and on the older seams the actions
// reach), so a test can say which unconverted function a handler called and
// with what.
#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "pending/seams_execute.h"
#include "sidebar/sidebarclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <vector>

namespace W11x {

using W10a::Check;
using W10a::CheckIs;

// One call of a seam: its address and its arguments as words (pointers as
// they are, cells as X then Y, positions as X, Y, Z).
struct SeamCall
{
	unsigned Address;
	std::vector<std::intptr_t> Args;
};
inline std::vector<SeamCall> calls;

inline std::intptr_t Word(std::intptr_t value) { return value; }
inline std::intptr_t Word(int value) { return value; }
inline std::intptr_t Word(bool value) { return value ? 1 : 0; }
template<class T>
std::intptr_t Word(T * pointer) { return reinterpret_cast<std::intptr_t>(pointer); }

template<class... A>
void Note(unsigned address, A... args)
{
	calls.push_back(SeamCall{address, {Word(args)...}});
}

// Whether call number `index` was seam `address` with exactly `args`.
inline bool Was(std::size_t index, unsigned address, std::initializer_list<std::intptr_t> args)
{
	if (index >= calls.size() || calls[index].Address != address || calls[index].Args.size() != args.size()) {
		return false;
	}
	std::size_t i = 0;
	for (std::intptr_t const arg : args) {
		if (calls[index].Args[i++] != arg) {
			return false;
		}
	}
	return true;
}

// How many calls of seam `address` were recorded.
inline int Count(unsigned address)
{
	int count = 0;
	for (SeamCall const & call : calls) {
		count += call.Address == address ? 1 : 0;
	}
	return count;
}

// MapClass::DamageArea (0x489280) is the real function: a blast is seen by
// a techno standing in its cell. Each hit a Witness takes is noted here in
// order: who, how far from the blast (0: the blast was at the witness's
// very position), the damage, the warhead, the attacker and its house.
struct Blast
{
	TechnoClass * Who;
	int Distance;
	int Damage;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	HouseClass * House;
	bool IgnoredDefenses;
};
inline std::vector<Blast> blasts;

// A techno that only records what hits it. Put() places it at `where` as
// (the next) object of the cell there; the test takes it off again with
// CellClass::FirstObject = nullptr.
struct Witness : FakeTechno
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool, HouseClass * attackingHouse) override
	{
		blasts.push_back(Blast{this, distance, *damage, warhead, attacker, attackingHouse, ignoreDefenses});
		return DamageState::Unaffected;
	}

	void Put(CoordStruct const & where)
	{
		Health = 1000;
		IsAlive = true;
		IsOnMap = true;
		InLimbo = false;
		Location = where;
		CellClass * const cell = MapClass::Instance.GetCellAt(
			CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)});
		NextObject = cell->FirstObject;
		cell->FirstObject = this;
	}
};

// What the recording seams answer.
struct Answers
{
	bool TeamArrives = true;         // 0x65D8E0, 0x65EC30
};
inline Answers answers;

// A mouse whose show / hide / release / capture are recorded under the
// addresses 0x7B9750 (ShowCursor), 0x7B9610 (HideCursor), 0x7B9930
// (ReleaseMouse) and 0x7B9A60 (CaptureMouse, slot 6): the addresses only
// tag the record of the virtual call.
struct RecordingMouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { Note(0x7B9610u); }
	void ShowCursor() override { Note(0x7B9750u); }
	void ReleaseMouse() override { Note(0x7B9930u); }
	void CaptureMouse() override { Note(0x7B9A60u, this); }
};

// Installs a recorder on every seam still pending that the actions reach,
// for its lifetime. The functions converted since wave 11a (the house,
// map, sidebar, weather and weapon callees of pending/seams_execute.h,
// wave 11b) run for real; the tests read their effects.
struct Seams
{
	template<class F>
	void On(unsigned address, F handler)
	{
		Guards.push_back(std::make_unique<Pending::Handler>(address, std::move(handler)));
	}

	Seams()
	{
		On(0x4F4480, [](MapClass * self) { Note(0x4F4480u, self); });
		On(0x655990, [](RadarClass * self) { Note(0x655990u, self); });
		On(0x54F720, [](InputManagerClass * self) { Note(0x54F720u, self); });
		// ScenarioClass::RecalcLighting's last step but one (the cells'
		// lighting), the lower range's.
		On(0x4AE4C0, []() { Note(0x4AE4C0u); });
		On(0x53B460, [](int duration) { Note(0x53B460u, duration); });
		// What the converted callees reach that is still pending: the
		// warps of HouseClass::ChronoWarpForcesTo (vehicle, infantry), the
		// map's Activate of SidebarClass::AddCameo, DisplayClass's MapCell
		// of RadarClass::MapCell, the base plan of HouseClass::
		// RestartBaseAtConYard, the lighting of a lightning storm, the
		// display call of TacticalClass::JumpToPlayerBase.
		On(0x4DF7F0, [](FootClass * self, CoordStruct coords) {
			Note(0x4DF7F0u, self, coords.X, coords.Y, coords.Z);
			return true;
		});
		On(0x522FE0, [](FootClass * self, CoordStruct coords) {
			Note(0x522FE0u, self, coords.X, coords.Y, coords.Z);
			return true;
		});
		On(0x6D04F0, [](TabClass * self, int control) {
			Note(0x6D04F0u, self, control);
			return true;
		});
		On(0x4A9890, [](DisplayClass * self, CellStruct * cell, HouseClass * house) {
			Note(0x4A9890u, self, int{cell->X}, int{cell->Y}, house);
			return true;
		});
		On(0x5054B0, [](HouseClass * self) { Note(0x5054B0u, self); });
		// TacticalClass::JumpToPlayerBase's call while a building is being
		// placed (its answer is not read).
		On(0x4A91B0, [](DisplayClass * self, CellStruct * result, CellStruct const * cell) {
			Note(0x4A91B0u, self, int{cell->X}, int{cell->Y});
			*result = *cell;
			return result;
		});
		On(0x53C280, []() { Note(0x53C280u); });
		// teams
		On(0x65D8E0, [](TeamTypeClass * type, int waypoint) {
			Note(0x65D8E0u, type, waypoint);
			return answers.TeamArrives;
		});
		On(0x65EC30, [](TeamTypeClass * type, int waypoint) {
			Note(0x65EC30u, type, waypoint);
			return answers.TeamArrives;
		});
		// movies
		On(0x72DDB0, []() { Note(0x72DDB0u); });
		On(0x72DEF0, []() { Note(0x72DEF0u); });
		On(0x6842F0, [](bool flag) { Note(0x6842F0u, flag); });
		On(0x5BF260, [](int movie, int theme, int first, int second, int third) {
			Note(0x5BF260u, movie, theme, first, second, third);
		});
		On(0x5BF390, [](int movie, bool pause) { Note(0x5BF390u, movie, pause); });

		SavedMouse = WWMouseClass::Instance;
		WWMouseClass::Instance = &Mouse;
		SavedInput = InputManagerClass::Instance;
		InputManagerClass::Instance = &Input;
	}

	~Seams()
	{
		WWMouseClass::Instance = SavedMouse;
		InputManagerClass::Instance = SavedInput;
	}

	std::vector<std::unique_ptr<Pending::Handler>> Guards;
	RecordingMouse Mouse;
	InputManagerClass Input;
	WWMouseClass * SavedMouse;
	InputManagerClass * SavedInput;
};

// Three houses of countries 5, 7 and 9; the third owns the trigger. Tag
// holds Trigger, OtherTag holds OtherTrigger. HouseA is the player.
struct Houses
{
	Houses()
	{
		CountryA.ArrayIndex = 5;
		CountryB.ArrayIndex = 7;
		CountryC.ArrayIndex = 9;
		HouseA.Type = &CountryA;
		HouseB.Type = &CountryB;
		Owner.Type = &CountryC;
		HouseA.ArrayIndex = 0;
		HouseB.ArrayIndex = 1;
		Owner.ArrayIndex = 2;
		Items[0] = &HouseA;
		Items[1] = &HouseB;
		Items[2] = &Owner;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		for (int & index : ScenarioClass::Instance->HouseIndices) {
			index = -1;
		}
		Trigger.House = &Owner;
		Tag.FirstTrigger = &Trigger;
		OtherTag.FirstTrigger = &OtherTrigger;
		HouseClass::CurrentPlayer = &HouseA;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass CountryA, CountryB, CountryC;
	HouseClass HouseA, HouseB, Owner;
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
	TriggerClass Trigger;
	TriggerClass OtherTrigger;
	TagClass Tag;
	TagClass OtherTag;
};

inline CellStruct const NoCell{0, 0};

// The rectangle the view keeps for a redraw of the 256 x 256 pixels around
// where the middle of `cell` at bridge height shows (what Apply100DamageAt
// and DestroyAttached ask for after hitting the bridge): worked out with
// the view's own projection and its dirty list, which is left empty. An
// empty rectangle when nothing would be kept.
inline RectangleStruct RedrawAround(CellStruct cell)
{
	Drawing::DirtyAreas.Count = 0;
	CoordStruct const middle{cell.X * 256 + 128, cell.Y * 256 + 128, InitialValues::g_b0e6d4};
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&middle, &client);
	TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{client.X - 128, client.Y - 128, 256, 256}, false);
	RectangleStruct const kept = Drawing::DirtyAreas.Count == 1 ? Drawing::DirtyAreas.Items[0].Rect : RectangleStruct{0, 0, 0, 0};
	Drawing::DirtyAreas.Count = 0;
	return kept;
}

inline bool Same(RectangleStruct const & left, RectangleStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Width == right.Width && left.Height == right.Height;
}

template<class T>
std::intptr_t P(T * pointer)
{
	return reinterpret_cast<std::intptr_t>(pointer);
}

} // namespace W11x
