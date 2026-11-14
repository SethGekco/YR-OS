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
#include "movie/movie.h"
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

class Surface;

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

// (The reinforcements, 0x65D8E0 and 0x65EC30, were recording seams with
// answers here; converted in wave 14a: tests/w14a_teamprobe.h.)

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
		// The screen drawn (GScreenClass::Render, 0x4F4480, converted in
		// wave 14a): its last step, the map object's slot 17 (0x4F45B0), is
		// noted; the tactical passes and the tab layer drawn before it are
		// silent.
		On(0x6D3D10, [](TacticalClass *, Surface *, bool, int) {});
		On(0x6D0A20, [](TabClass *, bool) {});
		On(0x4F45B0, [](MapClass * self) { Note(0x4F45B0u, self); });
		// The radar's pictures, made anew by RadarClass::sub_655990
		// (converted, wave 12a) for ResizePlayerView.
		// (RadarClass::sub_654650, 0x654650, is converted since wave 13b;
		// the picture maker it calls is noted and makes a 4 x 4 picture,
		// the foundation layout after it is noted.)
		On(0x6547C0, [](RadarClass * self, RectangleStruct * result, RectangleStruct *, RectangleStruct *, bool) {
			Note(0x6547C0u, self);
			self->unknown_1220 = new BSurface(4, 4);
			return result;
		});
		On(0x6563B0, [](RadarClass * self) { Note(0x6563B0u, self); });
		// The message pump the input manager's DoSomething (0x54F720,
		// converted in wave 12b) runs twice.
		On(0x5D4D50, []() { Note(0x5D4D50u); });
		// (The DSurface constructor ChronoScreenEffect::Start makes its
		// snapshot with, 0x4BA5A0, is converted since wave 13a: without a
		// DirectDraw object the surface has no pixels, and nothing is
		// copied into it.)
		// What the converted callees reach that is still pending: the
		// map's Activate of SidebarClass::AddCameo. (The base plan of
		// HouseClass::RestartBaseAtConYard, 0x5054B0, is converted since
		// wave 12b; the tests read the plan.)
		// (TabClass::Activate, 0x6D04F0, is converted since wave 13b; the
		// SidebarClass part it calls first is noted and answers "nothing
		// changed", which leaves the command bar alone.)
		On(0x6A7D70, [](SidebarClass * self, int control) {
			Note(0x6A7D70u, self, control);
			return false;
		});
		// (TacticalClass::JumpToPlayerBase's call while a building is being
		// placed, DisplayClass::SetCursorPos 0x4A91B0, is converted since
		// wave 12b and called directly; no test places a building there.)
		// movies (OwnerDraw::LoadFrame, 0x72DDB0, is converted since wave
		// 13b; a test that plays a movie sets OwnerDraw::FrameLoaded so the
		// loader leaves the frame alone)
		// The display mode set by ScenarioClass::ToggleDisplayMode (0x6842F0,
		// converted in wave 12b) around the movie: the size asked for (the
		// window is left as it was, so a handler run twice leaves the same
		// trace).
		On(0x560BF0, [](int width, int height) {
			Note(0x560BF0u, width, height);
			return true;
		});
		// Game::PlayMovie, under Game::PlayMovieByIndex (0x5BF260, converted
		// since wave 12b): the name, the theme, the four flags and whether
		// the battlefield was running meanwhile.
		On(0x5BED40, [](char const * name, int theme, char first, char second, char third, char fourth) {
			Note(0x5BED40u, name, theme, int{first}, int{second}, int{third}, int{fourth},
				Unsorted::TacticalActive ? 1 : 0);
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
