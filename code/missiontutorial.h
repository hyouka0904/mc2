// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorials in the mission (ROADMAP M2 S6): the "mission" steps of
// data/tutorial/<mode>.fit (code/coop/tutorial.h). A player who started a
// room's tutorial (code/mptutorial.h) sees them once, in the next mission:
// a card at the top of the screen, a frame around the area it explains.
// Multiplayer has no pause and clicks and keys belong to the game, so a
// card moves on by itself after its time, or when the game reports the
// event it waits for ("stats": the stats panel shown; "supply": a supply
// drop asked for). Nothing is sent to the network.
#pragma once

void MissionTutorialQueue(int key);		// coop::TutorialKey of the room; -1: none
// A mission of tutorial `key` starts: shows the queued cards if the key is
// the queued one (the host may have changed the mode or map since).
void MissionTutorialBegin(int key);
void MissionTutorialEvent(const char* name);
void MissionTutorialRender();			// each frame in the mission, over the HUD
