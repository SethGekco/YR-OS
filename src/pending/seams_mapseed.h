#pragma once

// Not game functions: the random-map generator's forwarding seams (wave 20a;
// AGENTS.md, runtime/pending.h). Each was Seam::Class_Method(args...) whose
// whole body was Pending::Call<R>(0xADDRESS, args...).
//
// Wave 20b closed all four: TerrainTypeClass::FindIndex 0x71DD80 (the LAT
// pass's tree placer and PlaceTiberium call it directly), RulesClass::Init
// 0x6686C0 and ScenarioClass::ReadScenarioINI 0x686B20 (MapSeedClass::
// InitMap calls them directly), all three converted by the upper range,
// and PreviewClass::SendPreview 0x5E7EB0, converted as NetShare::
// Send_Preview (session/netsharepreview.cpp; Generate's preview redraw
// calls it). No forwarder is open here.

namespace Seam {
} // namespace Seam
