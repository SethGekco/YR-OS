#pragma once

// Not a game function: the areas FoggedObjectClass::DrawIn (0x4D1890) is
// handed, for the tests of its callers (TacticalClass::RedrawFoggedObjects
// 0x6D3470 and the passes of TacticalClass::Render) now that it is real
// (wave 19a) and no pending handler sees its calls.
//
// DrawIn hands its area to nothing a test can watch. It only asks, of each
// fogged object in FoggedObjectClass::Index (in the order of the keys),
// whether its Bounds, moved onto the screen (less TacticalPos, plus
// ViewBounds' corner), overlap the area, and of a smudge that does, its
// type's picture (slot 39) before drawing it. A probe is a set of fogged
// smudges whose types answer no picture (so nothing is drawn) and count
// the asking:
//  - a first and a last one (the smallest and the largest key of the set)
//    that overlap any area: the first starts a run (the counts cleared,
//    the others placed for the view's position now), the last ends it and
//    hands the area on;
//  - for each screen row t from Low to High one whose rows are [t, t +
//    Big) and one whose rows are [t + 1 - Big, t + 1), and likewise for
//    the columns: the area's bottom is Low plus the number of the first
//    kind asked, its top High + 1 less the number of the second kind
//    asked, its right and left edges the same way.
// An edge beyond [Low, High + 1] reads as that bound; an empty area
// overlaps nothing and is not seen. DrawIn draws only with a game window
// (Game::hWnd) and a tactical view; the test gives them.
//
// The probe's six types are added at the end of SmudgeTypeClass::Array
// (the test must not change that list while the probe lives); its objects
// are entered in Index under the keys of cells (x, 3000 + n), off any map,
// and deleted with no tactical view (so they register no dirty area) when
// it goes; the types are then taken out of the list and kept.

#include "foggedobject/foggedobjectclass.h"
#include "graphics/surface.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace FogProbe {

using Seen = std::function<void(RectangleStruct const &)>;

class Probe;

// A smudge type without a picture that tells its probe when it is asked.
class Asked final : public SmudgeTypeClass
{
public:
	Asked(Probe & owner, int role) : Owner(owner), Role(role) {}
	SHPStruct * GetImage() const override;

	Probe & Owner;
	int Role;
};

class Probe
{
public:
	static constexpr int Low = -64;
	static constexpr int High = 1087;
	static constexpr int Span = High - Low + 1;
	static constexpr int Big = 1 << 24;

	enum Role { First, Last, RowBelow, RowAbove, ColumnRight, ColumnLeft, Roles };

	explicit Probe(Seen seen) : Noted(std::move(seen)), Row(3000 + Made()++ % 500)
	{
		for (int role = 0; role < Roles; ++role) {
			Types[role] = new Asked(*this, role);
			SmudgeTypeClass::Array.AddItem(Types[role]);
			Counts[role] = 0;
		}
		// Keys fall as x grows: the first at the largest x, the last at 0.
		Enter(Make(First, RectangleStruct{-Big, -Big, 2 * Big, 2 * Big}), Span * 4 + 1);
		for (int family = RowBelow; family <= ColumnLeft; ++family) {
			for (int i = 0; i < Span; ++i) {
				Enter(Make(family, RectangleStruct{}), 1 + (family - RowBelow) * Span + i);
			}
		}
		Enter(Make(Last, RectangleStruct{-Big, -Big, 2 * Big, 2 * Big}), 0);
	}

	~Probe()
	{
		TacticalClass * const view = TacticalClass::Instance;
		TacticalClass::Instance = nullptr;
		for (FoggedObjectClass * object : Objects) {
			delete object;
		}
		TacticalClass::Instance = view;
		// The types are taken out of the list and kept: a type's destructor
		// announces its pointer to every list (AbstractClass::
		// AnnounceExpiredPointer), which the test may have taken down.
		for (Asked * type : Types) {
			int const index = SmudgeTypeClass::Array.FindItemIndex(type);
			if (index != -1) {
				SmudgeTypeClass::Array.RemoveItem(index);
			}
		}
	}

	Probe(Probe const &) = delete;
	Probe & operator=(Probe const &) = delete;

	// Called by the types.
	void Asking(int role)
	{
		if (role == First) {
			Start();
			return;
		}
		if (role == Last) {
			int const left = High + 1 - Counts[ColumnLeft];
			int const top = High + 1 - Counts[RowAbove];
			int const right = Low + Counts[ColumnRight];
			int const bottom = Low + Counts[RowBelow];
			if (Noted) {
				Noted(RectangleStruct{left, top, right - left, bottom - top});
			}
			return;
		}
		++Counts[role];
	}

private:
	static int & Made()
	{
		static int made = 0;
		return made;
	}

	FoggedObjectClass * Make(int role, RectangleStruct bounds)
	{
		FoggedObjectClass * const object = new FoggedObjectClass();
		object->CoveredType = AbstractType::Smudge;
		object->unknown_54 = SmudgeTypeClass::Array.FindItemIndex(Types[role]);
		object->Bounds = bounds;
		Objects.push_back(object);
		RoleOf.push_back(role);
		return object;
	}

	void Enter(FoggedObjectClass * object, int x)
	{
		object->Location = CoordStruct{x * 256 + 128, Row * 256 + 128, 0};
		CellStruct const cell{static_cast<short>(x), static_cast<short>(Row)};
		FoggedObjectClass::Index.Add_Index(FoggedObjectClass::IndexKey(cell, AbstractType::Smudge), object);
	}

	// A run begins: the counts cleared and the rows and columns placed on
	// the map for the view's position now.
	void Start()
	{
		for (int & count : Counts) {
			count = 0;
		}
		TacticalClass const * const view = TacticalClass::Instance;
		int const dx = view->TacticalPos.X - DSurface::ViewBounds.X;
		int const dy = view->TacticalPos.Y - DSurface::ViewBounds.Y;
		int next[Roles] = {};
		for (std::size_t i = 0; i < Objects.size(); ++i) {
			int const role = RoleOf[i];
			if (role == First || role == Last) {
				continue;
			}
			int const t = Low + next[role]++;
			RectangleStruct screen{};
			switch (role) {
			case RowBelow:
				screen = RectangleStruct{-Big, t, 2 * Big, Big};
				break;
			case RowAbove:
				screen = RectangleStruct{-Big, t + 1 - Big, 2 * Big, Big};
				break;
			case ColumnRight:
				screen = RectangleStruct{t, -Big, Big, 2 * Big};
				break;
			default:
				screen = RectangleStruct{t + 1 - Big, -Big, Big, 2 * Big};
				break;
			}
			Objects[i]->Bounds = RectangleStruct{screen.X + dx, screen.Y + dy, screen.Width, screen.Height};
		}
	}

	Seen Noted;
	int Row;
	Asked * Types[Roles] = {};
	int Counts[Roles] = {};
	std::vector<FoggedObjectClass *> Objects;
	std::vector<int> RoleOf;
};

inline SHPStruct * Asked::GetImage() const
{
	Owner.Asking(Role);
	return nullptr;
}

} // namespace FogProbe
