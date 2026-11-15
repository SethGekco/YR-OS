#pragma once

// Not game functions: the world pass's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a"). No forwarder is
// open here.
//
// Wave 18a: the one forwarder of the world pass, 0x43B4C0 (the psychic
// detection test AnimClass::Update asks for a PsiWarning animation), was
// converted by the foundation pass: BuildingClass::PsychicDetects,
// building/buildingsmall.cpp; AnimClass::Update calls it directly.
