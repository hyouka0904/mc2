// SPDX-License-Identifier: GPL-3.0-only
// The game's side of the bot interface (-bot-port, proto/mc2api.proto):
// game info (M8 A3), one team's view of the battle (M8 A4) and orders
// (M8 A5). GameOS encodes and sends it (GameOS/gameos/bot/). Observing may
// not change the game: only reads, no random numbers, objectives by their
// resolved state. Orders go through the same code as the player's clicks
// (missiongui.cpp handleOrders, controlgui.cpp doStop).

#include "botapi.h"

#include "bldng.h"
#include "comndr.h"
#include "gos_bot.h"
#include "group.h"
#include "mclib.h"
#include "mission.h"
#include "mover.h"
#include "multplyr.h"
#include "objmgr.h"
#include "replay.h"
#include "tacordr.h"
#include "team.h"
#include "terrain.h"
#include "turret.h"
#include "warrior.h"
#include "coop/gamerules.h"
#include "coop/fog.h"
#include "coop/versus_game.h"

#include <algorithm>
#include <cmath>

extern float WeaponRanges[NUM_WEAPON_RANGE_TYPES][2];
extern float metersPerWorldUnit;

namespace {

bool playing() { return mission && mission->isActive(); }

int lastMissionResult = 0;

void gameInfo(gosBotGameInfo* info)
{
	const bool p = playing();
	info->in_mission = p;
	info->scenario_time = p ? scenarioTime : 0.0f;
	info->mission = p ? mission->getMissionFileName() : "";
	info->state_hash = p ? replay::StateHash() : 0;
	info->mission_result = p ? 0 : lastMissionResult;
}

uint32_t unitKind(MoverPtr m)
{
	switch (m->getObjectClass()) {
	case BATTLEMECH: return 1;
	case GROUNDVEHICLE: return 2;
	default: return 3;
	}
}

void fillDamage(MoverPtr m, gosBotUnit& u)
{
	for (long i = 0; i < m->numArmorLocations; i++) {
		u.armor += m->armor[i].curArmor;
		u.armor_max += m->armor[i].maxArmor;
	}
	for (long i = 0; i < m->numBodyLocations; i++) {
		u.internal += m->body[i].curInternalStructure;
		u.internal_max += m->body[i].maxInternalStructure;
	}
}

void fillWeapons(MoverPtr m, gosBotUnit& u)
{
	for (long i = m->numOther; i < m->numOther + m->numWeapons; i++) {
		MasterComponentPtr c = &MasterComponent::masterList[m->inventory[i].masterID];
		gosBotWeapon w;
		w.name = c->getName() ? c->getName() : "";
		w.ready = m->isWeaponReady(i);
		const long shots = m->getWeaponShots(i);
		w.ammo = shots == UNLIMITED_SHOTS ? -1 : (int32_t)shots;
		// in world units, like the positions (distanceFrom: metres = units * metersPerWorldUnit)
		w.range = coop::WeaponRange(m->getWatchID(false), WeaponRanges[c->getWeaponRange()][1], m->inventory[i].masterID) / metersPerWorldUnit;
		u.weapons.push_back(w);
	}
}

void heights(const gosBotObserveRequest& req, gosBotObservation* out)
{
	if (!land || !req.grid)
		return;
	out->grid = req.grid;
	const float cell = out->map_size / (float)req.grid;
	out->heights.reserve((size_t)req.grid * req.grid);
	for (uint32_t r = 0; r < req.grid; r++)
		for (uint32_t c = 0; c < req.grid; c++) {
			Stuff::Vector3D p;
			p.x = out->map_x0 + (c + 0.5f) * cell;
			p.y = out->map_y0 - (r + 0.5f) * cell;
			p.z = 0.0f;
			out->heights.push_back(land->getTerrainElevation(p));
		}
}

void objectives(TeamPtr team, gosBotObservation* out)
{
	if (!team)
		return;
	for (EList<CObjective*, CObjective*>::EIterator it = team->objectives.Begin(); !it.IsDone(); it++) {
		CObjective* o = *it;
		if (!o->IsActive() || o->IsHiddenTrigger())
			continue;
		gosBotObjective b;
		// English, whatever language the game shows
		b.title = o->TitleUseResourceString() ? gos_GetEnglishResourceString(gosResourceHandle, o->TitleResourceStringID())
		                                      : (const char*)o->Title().Data();
		b.primary = o->Priority() == 1;
		// the resolved state only: Status() evaluates conditions
		b.status = !o->IsResolved() ? 0 : o->ResolvedStatus() == OS_SUCCESSFUL ? 1 : 2;
		b.has_marker = o->DisplayMarker() != 0;
		b.marker_x = o->MarkerX();
		b.marker_y = o->MarkerY();
		for (CObjective::EIterator c = o->Begin(); !c.IsDone(); c++)
			if (const unsigned long id = (*c)->TargetWatchID())
				b.targets.push_back((uint32_t)id);
		out->objectives.push_back(b);
	}
}

// Units and turrets have watch ids. Many buildings get one only when
// something targets them, and giving one here would change the game, so
// those are named by their object handle with the top bit set.
const uint32_t kHandleId = 0x80000000u;

uint32_t objectId(GameObjectPtr o)
{
	const uint32_t w = o->getWatchID(false);
	return w ? w : (kHandleId | (uint32_t)o->getHandle());
}

GameObjectPtr objectById(uint32_t id)
{
	if (id & kHandleId)
		return ObjectManager->get((GameObjectHandle)(id & ~kHandleId));
	return ObjectManager->getByWatchID(id);
}

void addBuilding(GameObjectPtr b, uint32_t kind, TeamPtr viewer, bool always, gosBotObservation* out)
{
	if (!b || b->getFlag(OBJECT_FLAG_REMOVED))
		return;
	TeamPtr bt = b->getTeam();
	const bool capturable = viewer && b->isCaptureable(viewer->getId());
	if (!always && !bt && !capturable)
		return; // scenery
	gosBotBuilding g;
	g.id = objectId(b);
	g.team = bt ? bt->getId() : -1;
	g.name = b->getName() ? b->getName() : "";
	g.kind = kind;
	const Stuff::Vector3D p = b->getPosition();
	g.x = p.x;
	g.y = p.y;
	g.destroyed = b->isDestroyed();
	g.capturable = capturable;
	out->buildings.push_back(g);
}

void observe(const gosBotObserveRequest& req, gosBotObservation* out)
{
	if (!playing() || !ObjectManager)
		return;
	TeamPtr team = (req.team >= 0 && req.team < Team::numTeams) ? Team::teams[req.team] : Team::home;
	out->scenario_time = scenarioTime;
	out->team = team ? team->getId() : -1;
	out->explored = coop::FogExploredPermille(out->team);
	if (coop::VersusActive()) {	// api 7: versus points and bars (M7)
		const coop::VersusState& v = coop::VersusNow();
		out->versus_mode = (uint32_t)v.mode;
		out->bar_target = (uint32_t)coop::VersusRulesNow().barTarget * 1000u;
		for (int s = 0; s < coop::kVersusSides; s++)
			out->bars.push_back((uint32_t)(v.barMs[s] < 0 ? 0 : v.barMs[s]));
		for (int k = 0; k < v.numPoints; k++) {
			gosBotCapturePoint c;
			c.x = (float)v.points[k].x;
			c.y = (float)v.points[k].y;
			c.base = v.points[k].base;
			c.owner = v.points[k].owner;
			c.capturer = v.points[k].capturer;
			c.progress_ms = (uint32_t)(v.points[k].progressMs < 0 ? 0 : v.points[k].progressMs);
			out->points.push_back(c);
		}
	}
	if (land) {
		out->map_x0 = Terrain::mapTopLeft3d.x;
		out->map_y0 = Terrain::mapTopLeft3d.y;
		out->map_size = Terrain::worldUnitsMapSide;
	}
	heights(req, out);

	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || m->getFlag(OBJECT_FLAG_REMOVED))
			continue;
		TeamPtr mt = m->getTeam();
		uint32_t contact;
		if (team && (mt == team || team->isFriendly(mt)))
			contact = GOS_BOT_CONTACT_OWN;
		else if (team) {
			const long s = m->getContactStatus(team->getId(), true);
			contact = s == CONTACT_VISUAL ? GOS_BOT_CONTACT_VISUAL
			        : s == CONTACT_NONE ? GOS_BOT_CONTACT_NONE : GOS_BOT_CONTACT_SENSOR;
		} else
			contact = GOS_BOT_CONTACT_NONE;
		if (contact == GOS_BOT_CONTACT_NONE && !req.all)
			continue;
		const bool full = req.all || contact == GOS_BOT_CONTACT_OWN || contact == GOS_BOT_CONTACT_VISUAL;

		gosBotUnit u;
		u.id = m->getWatchID(false);
		u.team = mt ? mt->getId() : -1;
		u.commander = full ? m->getCommanderId() : -1;
		const Stuff::Vector3D p = m->getPosition();
		u.x = p.x;
		u.y = p.y;
		u.z = p.z;
		u.contact = contact;
		if (full) {
			u.name = m->getName() ? m->getName() : "";
			u.kind = unitKind(m);
			u.heading = m->getRotation();
			fillDamage(m, u);
			u.destroyed = m->isDestroyed();
			u.disabled = m->isDisabled();
		}
		if (req.all || contact == GOS_BOT_CONTACT_OWN)
			fillWeapons(m, u);
		out->units.push_back(u);
	}
	objectives(team, out);
	for (long i = 0; i < ObjectManager->numTurrets; i++)
		addBuilding(ObjectManager->getTurret(i), 2, team, true, out);
	for (long i = 0; i < ObjectManager->numBuildings; i++)
		addBuilding(ObjectManager->getBuilding(i), 1, team, false, out);
}

// ---- Orders ----

Stuff::Vector3D groundPoint(float x, float y)
{
	Stuff::Vector3D p;
	p.x = x;
	p.y = y;
	p.z = land ? land->getTerrainElevation(p) : 0.0f;
	return p;
}

// One unit takes the order: locally, or through the host in a LAN client
void give(MoverPtr m, TacticalOrder& order)
{
	order.pack(NULL, NULL);
	if (MPlayer && !MPlayer->isServer()) {
		MPlayer->sendPlayerOrder(&order, false, 1, &m);
		return;
	}
	order.attackParams.range = (FireRangeType)m->attackRange;
	order.pack(NULL, NULL);
	m->handleTacticalOrder(order);
}

std::string order(int teamId, const gosBotOrder& o)
{
	if (!playing() || !ObjectManager)
		return "no mission";
	TeamPtr team = (teamId >= 0 && teamId < Team::numTeams) ? Team::teams[teamId] : Team::home;
	if (!team)
		return "no such team";
	std::vector<MoverPtr> units;
	for (uint32_t id : o.units) {
		GameObjectPtr obj = ObjectManager->getByWatchID(id);
		if (!obj || !obj->isMover())
			return "unit " + std::to_string(id) + " does not exist";
		MoverPtr m = (MoverPtr)obj;
		if (m->getTeam() != team)
			return "unit " + std::to_string(id) + " is not on team " + std::to_string(team->getId());
		if (MPlayer && team == Team::home && (!Commander::home || m->getCommander() != Commander::home))
			return "unit " + std::to_string(id) + " belongs to another player";
		if (m->isDestroyed() || m->isDisabled())
			return "unit " + std::to_string(id) + " is out of action";
		if (std::find(units.begin(), units.end(), m) == units.end())
			units.push_back(m);
	}
	if (units.empty())
		return "no units";

	GameObjectPtr target = NULL;
	if (o.kind == GOS_BOT_ORDER_ATTACK || o.kind == GOS_BOT_ORDER_CAPTURE) {
		target = objectById(o.target);
		if (!target || target->getFlag(OBJECT_FLAG_REMOVED) || target->isDestroyed())
			return "target " + std::to_string(o.target) + " does not exist";
	}
	const long travel = o.walk ? TRAVEL_MODE_SLOW : TRAVEL_MODE_FAST;
	TacticalOrder t;
	switch (o.kind) {
	case GOS_BOT_ORDER_MOVE:
	case GOS_BOT_ORDER_JUMP: {
		const bool jump = o.kind == GOS_BOT_ORDER_JUMP;
		const Stuff::Vector3D goal = groundPoint(o.x, o.y);
		if (!Terrain::IsGameSelectTerrainPosition(goal))
			return "outside the map";
		std::vector<Stuff::Vector3D> goals(units.size() < MAX_MOVERS ? MAX_MOVERS : units.size());
		if (jump)
			MoverGroup::calcJumpGoals(goal, (long)units.size(), goals.data(), NULL);
		else
			MoverGroup::calcMoveGoals(goal, (long)units.size(), goals.data());
		for (size_t i = 0; i < units.size(); i++) {
			TacticalOrder mo;
			if (jump) {
				mo.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_JUMPTO_POINT, false);
				mo.moveParams.wayPath.mode[0] = TRAVEL_MODE_JUMP;
				mo.setWayPoint(0, goals[i]);
			} else {
				LocationNode path;
				path.location = goals[i];
				path.run = !o.walk;
				path.next = NULL;
				mo.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_MOVETO_POINT, false);
				mo.initWayPath(&path);
				mo.moveParams.wayPath.mode[0] = travel;
			}
			mo.moveParams.wait = false;
			give(units[i], mo);
		}
		return "";
	}
	case GOS_BOT_ORDER_ATTACK:
		if (team->isFriendly(target->getTeam()) || target->getTeam() == team)
			return "target " + std::to_string(o.target) + " is friendly";
		if (target->isMover() && ((MoverPtr)target)->getContactStatus(team->getId(), true) == CONTACT_NONE)
			return "target " + std::to_string(o.target) + " is not in sight";
		t.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_ATTACK_OBJECT);
		t.targetWID = target->getWatchID();
		t.attackParams.type = ATTACK_TO_DESTROY;
		t.attackParams.method = ATTACKMETHOD_RANGED;
		t.attackParams.pursue = true;
		t.moveParams.wayPath.mode[0] = travel;
		break;
	case GOS_BOT_ORDER_ATTACK_POINT:
		t.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_ATTACK_POINT);
		t.targetWID = 0;
		t.attackParams.targetPoint = groundPoint(o.x, o.y);
		t.attackParams.type = ATTACK_TO_DESTROY;
		t.attackParams.method = ATTACKMETHOD_RANGED;
		t.attackParams.pursue = true;
		t.moveParams.wayPath.mode[0] = travel;
		break;
	case GOS_BOT_ORDER_STOP:
		t.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_STOP);
		break;
	case GOS_BOT_ORDER_CAPTURE:
		if (!target->isCaptureable(team->getId()))
			return "target " + std::to_string(o.target) + " cannot be captured";
		for (MoverPtr m : units)
			if (m->getObjectClass() != BATTLEMECH || m->getMoveType() != MOVETYPE_GROUND)
				return "only walking mechs capture";
			else if (target->getCaptureBlocker(m))
				return "an enemy is guarding the target";
		t.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_CAPTURE);
		t.targetWID = target->getWatchID();
		t.attackParams.type = ATTACK_NONE;
		t.attackParams.method = ATTACKMETHOD_RAMMING;
		t.attackParams.pursue = true;
		t.moveParams.wayPath.mode[0] = travel;
		break;
	default:
		return "unknown order";
	}
	for (MoverPtr m : units) {
		TacticalOrder mo = t;
		give(m, mo);
	}
	return "";
}

} // namespace

void BotApiMissionEnded(long result)
{
	lastMissionResult = (result > mis_PLAYER_DRAW) ? 1 : (result < mis_PLAYER_DRAW) ? -1 : 0;
	gos_BotMissionEnded();
}

void BotApiRegister()
{
	gos_BotSetGameInfo(gameInfo);
	gos_BotSetObserver(observe);
	gos_BotSetOrderHandler(order);
}
