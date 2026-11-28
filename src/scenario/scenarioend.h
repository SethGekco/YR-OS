#pragma once

// The scenario's end (wave 23a foundation; Do_Restart and Do_Abort wave
// 24a): what the main loop's end-of-game handler (Game::Handle_End
// 0x55CFD0, game/mainloop.h) runs when the player won or lost, a restart
// or an exit was asked for (game/mainloop.h PlayerWon, PlayerLost,
// RestartRequested, ExitRequested). The Tiberian Sun names; YRpp
// has no declaration.

// (?) The player won. Both functions begin the same way: a network or
// skirmish game that is not a recording played back leaves the network
// (NetQueue::Wait_To_Exit_Game, Disconnect_Gracefully); Game::ScenarioStarted
// and Unsorted::TacticalActive are cleared, the scenario's ElapsedTimer
// stopped (its running ticks added); the in-game movies stopped, the
// mouse let go (WWMouse slot 16 on DSurface::Hidden, ReleaseMouse), the
// map's cursor set to 0 and the mouse hidden; the paused sound levels
// faded out and waited for, the announcer given up to 300 ticks of the
// tick stopwatch to finish (Game::CallBack meanwhile), then every sound
// stopped and the paused volume set to 0x4000 again. Do_Win: when both of
// the window's sizes differ from the shell's, the video mode goes back to
// the shell's (logged).
//
// A network or skirmish game (not campaign): when no recording plays
// back, unknown_2344 is counted up and (an Internet game) the WOL away
// message set to TXT_AWAY_SCORESCREEN; the score screen: a co-operative
// mode (slot 2 of the game mode, LAN or Internet) draws the dialog frame,
// otherwise NetworkText is emptied and the multiplayer score screen shown
// (Seam::MPScore_Presentation); the game mode's slot 42 says whether the
// campaign goes on; ScoreColumn moves on (4 becomes 3). Going on: slot 43,
// the away message cleared, then the campaign's way below. Otherwise (and
// for a recording played back): NetworkText emptied, slot 41 with 1,
// IsActive false, the away message cleared.
//
// The campaign's way: WinMovie; unless a recording plays back, the input
// flushed (InputManagerClass::DoSomething), the score screen (unless
// SkipScore; ScoreClass::Presentation), PostScoreMovie and
// PreMapSelectMovie when set; a game whose protected data is missing or
// that is OneTimeOnly ends (IsActive false, the mouse shown); an
// EndOfGame scenario plays its campaign's FinalMovie (when it has a
// campaign) and the credits (Show_Who_Was_Responsible, ego/credits.h)
// and ends the same way; outside a co-operative mode the next mission is
// chosen: with SkipMapSelect the next scenario (AltNextScenario when
// global variable 1 is set) is taken (Seam::Next_Mission), otherwise the
// map selection runs with the mouse shown (Seam::Map_Selection); the input
// flushed again.
// Then the mouse is shown, the carried-over state captured (EvadeClass),
// TechLevel counted up; a co-operative mode makes the network interface
// again (a LAN game a new IPXInterfaceClass), keeps the player rows, the
// AI slots' colours, countries and difficulties and AIPlayers across the
// lobby's network start (NetShare::Init_Lobby_Network; failing, the
// interface goes and IsActive is false) and flushes the input. IsActive
// is whether the protected data is there; without it the mouse is shown
// and that is all. The next scenario (FileName, CampaignIndex) is started
// until it starts; a co-operative mode connects the players and sets the
// network timing (a LAN game: retries every max(response + 2, 15) ticks
// and globally max(response + 2, 60); an Internet game without a
// precalculated frame rate the first only, with 60); the carried-over
// state applied, the tooltips set as the options say, the map drawn and
// the palette faded in over 7 ticks. The mouse stays hidden. Named after
// the Tiberian Sun function.
void Do_Win();

// (?) The player lost: Do_Win's beginning without the video mode check,
// which comes after the cursor is hidden (the same both-sizes test). The
// network part as Do_Win's (the away text logged at another line). The
// campaign's way: LoseMovie, the dialog frame drawn; a campaign game that
// is not a recording played back asks TXT_TO_REPLAY (TXT_YES, TXT_NO);
// anything but Yes, and a recording played back, ends with IsActive false
// unless the network part said go on. Replaying: the away text
// TXT_AWAY_LOADING (an Internet game), the co-operative network set-up as
// in Do_Win (failing: IsActive false, the away message cleared for an
// Internet game), the same scenario started once without its briefing,
// the network timing as in Do_Win, the carried-over state applied, the
// tooltips set, the map drawn; an Internet game clears the away message.
// Named after the Tiberian Sun function.
void Do_Lose();

// (?) A restart (Game_Handle_End when RestartRequested was set): the
// dialog frame loaded (OwnerDraw::LoadFrame), back to the shell's video
// mode when both sizes differ; ScenarioStarted and TacticalActive
// cleared, the tooltips off, the scenario's ElapsedTimer stopped, the
// in-game movies stopped; a countdown of 60 system ticks started; the
// theme stopped (fading), the effects, the tracked sounds and both
// announcer streams stopped, the cursor 0, the input flushed; the same
// scenario started once without its briefing, the carried-over state
// applied (EvadeClass::Do); the rest of the 60 ticks waited out
// (Game::CallBack); the input flushed again, the tooltips as the options
// say and the map drawn. Named after the Tiberian Sun function.
void Do_Restart();

// (?) An abort (Game_Handle_End when ExitRequested was set): ScenarioStarted
// and TacticalActive cleared, the ElapsedTimer stopped, the scenario's
// TechLevel (+0x1254) set to 1; the in-game movies stopped, the input
// flushed, the mouse let go (slot 16 on DSurface::Hidden, ReleaseMouse),
// the cursor 0, the theme stopped (fading); the paused levels faded out,
// EVA_BattleControlTerminated announced (type 2), the fade waited for, the
// announcer given up to 300 ticks of the tick stopwatch, then every sound
// stopped and the paused volume 0x4000 again; back to the shell's video
// mode when both sizes differ; Game::IsActive cleared. Named after the
// Tiberian Sun function.
void Do_Abort();
