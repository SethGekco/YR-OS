#pragma once

// Not game functions: the forwarding seams of the lower range (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "mission/missioncontrolclass.h"
#include "runtime/structures.h"

class AbstractClass;
class AirstrikeClass;
class BuildingClass;
class CellClass;
template<class T> class DynamicVectorClass;
class FootClass;
class HouseClass;
class ObjectClass;
class SidebarClass;
class TacticalClass;
class TechnoClass;

namespace Seam {

// (0x65E850 was a seam here; it is Reinforcements::Create_Air_Reinforcement
// since wave 15a.)

// (?) The action `action` becomes over `cell` and `object` once the
// planning keys are read (0x731BF0): 1 becomes 0x3E and 5 0x3F while they
// say so, anything else stays. A __fastcall free function (`action` in
// ECX, `cell` in EDX). Caller: DisplayClass::ConvertAction (0x4AAE90).
int sub_70F0B0(int action, CellStruct const * cell, ObjectClass * object);

// (?) Two constant cursor numbers (0x47 and 0x16 in the executable's
// bodies: mov eax, imm; ret). Caller: DisplayClass::ConvertAction
// (0x4AAE90), for the actions 0x3E / 0x3F and 0x1A.
int sub_731CB0();
int sub_731CC0();

// (?) Clears Game::SelectionCommandFlag (0xB0FE58; its body is that one
// store). Callers: DisplayClass::LeftMouseButtonUp (0x4AB9B0), on every
// way out.
void sub_731CF0();

// (?) The tactical view's selection band, when it has one: its corners
// ordered, the objects inside handed to `callback` (0x6DA5C0), the band
// forgotten. A __thiscall on the view with the callback, a __thiscall
// function taking the object in ECX in the executable. Caller:
// DisplayClass::LeftMouseButtonUp (0x4AB9B0), with
// DisplayClass::SelectBandObject (0x4AC2B0).
void TacticalClass_sub_6D9FF0(TacticalClass * self, void (*callback)(ObjectClass * object));

// (?) The planning mode's two checks of the selection before an order
// goes to it (PlanMgr.cpp): 0x639040 true outside planning mode, else
// whether every selected techno can take one more planning node; 0x639130
// whether the house's planning nodes stay within 128. Caller:
// DisplayClass::LeftMouseButtonUp (0x4AB9B0), for the actions that are
// not plain selections or sidebar modes.
bool sub_639040();
bool sub_639130();

// (?) The select-by-type commands for the type named `id` (its ID): 0x7327D0
// (YRpp's Game::UICommands_TypeSelect) adds every unit of the type, 0x732600
// takes them away. A __fastcall with the name in ECX. Callers:
// DisplayClass::LeftMouseButtonUp (0x4AB9B0), clicking an object while
// select-by-type is on.
void Game_UICommands_TypeSelect_7327D0(char const * id);
void sub_732600(char const * id);

} // namespace Seam
