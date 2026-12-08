// SPDX-License-Identifier: GPL-3.0-only
// Test scripts click buttons by their GUI id ('button <id>' in -input-script,
// see GameOS/gameos/utils/input_script.h). The GUI tells GameOS where each
// shown button is drawn, in screen coordinates (Environment.screenWidth /
// Height); it costs nothing unless a script is running.
#pragma once

void gos_ScriptNoteButton(long id, float left, float top, float right, float bottom);

// The window position of the middle of a button shown in this or the last
// frame. False when no button with that id is shown.
bool gos_ScriptButtonCentre(long id, int* x, int* y);

// Prints the buttons shown in the last frame: "[input] buttons id@x,y ..."
void gos_ScriptListButtons();

// Called once a frame before the GUI draws: forgets the frame before last.
void gos_ScriptNewFrame();
