// SPDX-License-Identifier: GPL-3.0-only
// Test scripts click buttons by their GUI id ('button <id>' in -input-script,
// see GameOS/gameos/utils/input_script.h). The GUI tells GameOS where each
// shown button is drawn, in screen coordinates (Environment.screenWidth /
// Height); it costs nothing unless a script is running.
#pragma once

#include <string>

// A disabled button is noted too (the click log names it), but 'button <id>'
// holds until the button is enabled.
void gos_ScriptNoteButton(long id, float left, float top, float right, float bottom, bool enabled = true);

// The window position of the middle of an enabled button shown in this or
// the last frame. False when no enabled button with that id is shown.
bool gos_ScriptButtonCentre(long id, int* x, int* y);

// Ids of units for 'point unit <index>' and 'point enemy'. While a script
// holds for one, the game is asked for it every frame and answers with a
// screen position on the unit once it is in view.
const long kScriptUnitId = 2000000;
const long kScriptEnemyId = 2010000;
bool gos_ScriptWantsUnit(long* id);
void gos_ScriptUnitIsAt(float x, float y);

// Prints the buttons shown in the last frame: "[input] buttons id@x,y ..."
void gos_ScriptListButtons();

// " on button <id>" for the shown button under that window position (the
// topmost), with " (id shared)" when other shown buttons have the same id;
// empty when there is none. Scripted clicks log it, so a test can tell which
// button a coordinate click hit.
std::string gos_ScriptButtonAt(int x, int y);

// Called once a frame before the GUI draws: forgets the frame before last.
void gos_ScriptNewFrame();
