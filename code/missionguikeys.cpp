//===========================================================================//
// MissionInterfaceManager parts this port added: the debug and cheat keys
// behind MC2_DEBUG_KEYS (the original release build had none) and the
// hold-Tab match stats panel (F12, drawn by statsoverlay.cpp). The rest of
// the mission interface is missiongui.cpp.
//===========================================================================//

#include <cstring>
#include "gos_env.h"
#include "missiongui.h"
#include "statsoverlay.h"
#include "coop/resupply_game.h"
#include "missiontutorial.h"

// The original game left the debug and cheat keys out of its release
// build (FINAL). They work only with MC2_DEBUG_KEYS=1 here (tests use them).
static bool InitDebugKeys (void) {
	const char* v = gos_Env(GosEnv::DEBUG_KEYS);
	return(v && v[0] && strcmp(v, "0"));
}
bool DebugKeysEnabled = InitDebugKeys();

// Commands the original release build compiled out (their bodies are
// under #ifndef FINAL)
bool MissionInterfaceManager::isDebugCommand (COMMAND function) {
	static const COMMAND debug[] = {
		&MissionInterfaceManager::rotateLightLeft, &MissionInterfaceManager::rotateLightRight,
		&MissionInterfaceManager::rotateLightUp, &MissionInterfaceManager::rotateLightDown,
		&MissionInterfaceManager::drawTerrain, &MissionInterfaceManager::drawOverlays,
		&MissionInterfaceManager::drawBuildings, &MissionInterfaceManager::showGrid,
		&MissionInterfaceManager::recalcLights, &MissionInterfaceManager::drawClouds,
		&MissionInterfaceManager::drawFog, &MissionInterfaceManager::usePerspective,
		&MissionInterfaceManager::toggleGUI, &MissionInterfaceManager::drawTGLShapes,
		&MissionInterfaceManager::drawWaterEffects, &MissionInterfaceManager::recalcWater,
		&MissionInterfaceManager::drawShadows, &MissionInterfaceManager::changeLighting,
		&MissionInterfaceManager::quickDebugInfo, &MissionInterfaceManager::setGameObjectWindow,
		&MissionInterfaceManager::pageGameObjectWindow1, &MissionInterfaceManager::pageGameObjectWindow2,
		&MissionInterfaceManager::pageGameObjectWindow3, &MissionInterfaceManager::rotateObjectLeft,
		&MissionInterfaceManager::rotateObjectRight, &MissionInterfaceManager::jumpToDebugGameObject1,
		&MissionInterfaceManager::jumpToDebugGameObject2, &MissionInterfaceManager::jumpToDebugGameObject3,
		&MissionInterfaceManager::toggleDebugWins, &MissionInterfaceManager::showMovers,
		&MissionInterfaceManager::cullPathAreas, &MissionInterfaceManager::teleport,
		&MissionInterfaceManager::globalMapLog, &MissionInterfaceManager::brainDead,
		&MissionInterfaceManager::goalPlan, &MissionInterfaceManager::enemyGoalPlan,
		&MissionInterfaceManager::showVictim, &MissionInterfaceManager::damageObject1,
		&MissionInterfaceManager::damageObject2, &MissionInterfaceManager::damageObject3,
		&MissionInterfaceManager::damageObject4, &MissionInterfaceManager::damageObject5,
		&MissionInterfaceManager::damageObject6, &MissionInterfaceManager::damageObject0,
	};
	for (size_t i = 0; i < sizeof(debug) / sizeof(debug[0]); i++)
		if (function == debug[i])
			return(true);
	return(false);
}

// Tab held: the match stats panel (F12). Called every frame while held.
int MissionInterfaceManager::showMatchStats()
{
	if ( !bShowMatchStats )
	{
		LogMatchStats();
		MissionTutorialEvent( "stats" );
	}
	bShowMatchStats = 1;
	return 1;
}

int MissionInterfaceManager::hideMatchStats()
{
	if ( bShowMatchStats )
		fprintf( stderr, "[stats] panel hidden\n" );
	bShowMatchStats = 0;
	return 1;
}

// K: a supply drop at the cursor (new LAN modes, M2 S3; the host checks
// the cooldown and resource points, code/coop/resupply_game.cpp)
int MissionInterfaceManager::callSupply()
{
	coop::CallSupplyAt( wPos );
	return 1;
}
