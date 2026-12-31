// SPDX-License-Identifier: GPL-3.0-only
#include "supportcalls.h"
#include "supportflight.h"

#include "missiongui.h"
#include "controlgui.h"
#include "mission.h"
#include "mover.h"
#include "objmgr.h"
#include "multplyr.h"
#include "team.h"
#include "comndr.h"
#include "gamecam.h"
#include "gamesound.h"
#include "sounds.h"
#include "logisticsdata.h"
#include "prefs.h"
#include "replay.h"
#include "bdactor.h"
#include "weaponfx.h"

extern CPrefs prefs;
extern bool MLRVertexLimitReached;
extern MidLevelRenderer::MLRClipper* theClipper;

namespace support {
namespace {

struct VehicleInfo {
	long		vehicle;
	const char*	pilot;
	long		sound;
};

const VehicleInfo kVehicles[] = {
	{ REPAIR_TRUCK,		"PMWRepair",		SUPPORT_REPAIR },
	{ SCOUT,			"PMWScout",			SUPPORT_SCOUT },
	{ MINELAYER,		"PMWMinelayer",		SUPPORT_MINELAYER },
	{ RECOVERY_TEAM,	"PMWRecover",		SUPPORT_RECOVER },
	{ ARTILLERY_PIECE,	"PMWGuardTower",	SUPPORT_ARTILLERY },
};

const VehicleInfo* InfoOf (long vehicle)
{
	for (const VehicleInfo& v : kVehicles)
		if (v.vehicle == vehicle)
			return &v;
	return NULL;
}

struct Transport {
	BldgAppearance*		craft = NULL;		// NULL: none in the air
	long				vehicle = 0;
	Stuff::Vector3D		pos;				// where it was called to
	bool				delivered = false;	// vehicle dropped, or 'Mech recovered
	MoverPtr			mech = NULL;		// to recover
	float				hoverStart = 0.0f;
	MoverPtr			dropped = NULL;		// single player: started when the VTOL is gone
	long				droppedIndex = -1;	// LAN: the same, by its roster index
	bool				askedRecovery = false;	// LAN: the host was asked to finish it
	char				pilotName[32] = "";	// LAN: who takes the 'Mech over
	gosFX::Effect*		dustCloud = NULL;
	gosFX::Effect*		recoveryBeam = NULL;

	bool isRecovery () const { return vehicle == RECOVERY_TEAM; }
};

Transport transports[MAX_TEAMS];

//---------------------------------------------------------------------------
// Effects

gosFX::Effect* MakeEffect (long weaponEffect)
{
	const char* name = weaponEffects->GetEffectName(weaponEffect);
	if (strcmp(name, "NONE") == 0)
		return NULL;
	Check_Object(gosFX::EffectLibrary::Instance);
	gosFX::Effect::Specification* spec = gosFX::EffectLibrary::Instance->Find(name);
	if (!spec)
		return NULL;
	gosFX::Effect* effect = gosFX::EffectLibrary::Instance->MakeEffect(spec->m_effectID, 0);
	gosASSERT(effect != NULL);
	MidLevelRenderer::MLRTexturePool::Instance->LoadImages();
	return effect;
}

Stuff::LinearMatrix4D EffectOrigin (const Transport& t)
{
	const Stuff::Vector3D at = t.craft->position;
	Stuff::Point3D origin;
	origin.x = -at.x;
	origin.y = at.z;
	origin.z = at.y;
	Stuff::LinearMatrix4D matrix;
	matrix.BuildRotation(Stuff::EulerAngles(0.0f, 0.0f, 0.0f));
	matrix.BuildTranslation(origin);
	return matrix;
}

void StartEffect (const Transport& t, gosFX::Effect* effect)
{
	if (!effect)
		return;
	Stuff::LinearMatrix4D origin = EffectOrigin(t);
	gosFX::Effect::ExecuteInfo info((Stuff::Time)scenarioTime, &origin, NULL);
	effect->SetLoopOff();
	effect->SetExecuteOn();
	effect->Start(&info);
}

void UpdateEffect (const Transport& t, gosFX::Effect* effect)
{
	if (!effect || !effect->IsExecuted())
		return;
	Stuff::LinearMatrix4D origin = EffectOrigin(t);
	Stuff::OBB boundingBox;
	gosFX::Effect::ExecuteInfo info((Stuff::Time)scenarioTime, &origin, &boundingBox);
	effect->Execute(&info);
}

void DrawEffect (const Transport& t, gosFX::Effect* effect)
{
	if (!effect || !effect->IsExecuted() || MLRVertexLimitReached)
		return;
	Stuff::LinearMatrix4D origin = EffectOrigin(t);
	gosFX::Effect::DrawInfo drawInfo;
	drawInfo.m_clipper = theClipper;
	drawInfo.m_parentToWorld = &origin;
	effect->Draw(&drawInfo);
}

void KillEffect (gosFX::Effect*& effect)
{
	if (effect) {
		effect->Kill();
		delete effect;
		effect = NULL;
	}
}

//---------------------------------------------------------------------------

bool IsLocalPlayer (long commanderID)
{
	return MPlayer ? (commanderID == MPlayer->commanderID) : (commanderID == Commander::home->getId());
}

// The transport for t.vehicle, with its effects
void MakeCraft (Transport& t)
{
	const char* name = t.isRecovery() ? "karnov" : "vtol";
	AppearanceType* type = appearanceTypeList->getAppearance(BLDG_TYPE << 24, (char*)name);
	t.craft = new BldgAppearance;
	t.craft->init(type);
	if (!t.dustCloud && prefs.useNonWeaponEffects)
		t.dustCloud = MakeEffect(t.isRecovery() ? KARNOV_DUST_CLOUD : VTOL_DUST_CLOUD);
	if (t.isRecovery() && !t.recoveryBeam)
		t.recoveryBeam = MakeEffect(KARNOV_RECOVERY_BEAM);
}

void PlaceCraft (Transport& t, const Stuff::Vector3D& pos)
{
	t.craft->setObjectParameters(pos, 0, false, Team::home->id, 0);
	t.craft->update();
	t.craft->setInView(true);
	t.craft->setVisibility(1, 1);
	t.craft->rotation = 0.0f;
}

void FlyIn (long commanderID, long vehicle, const Stuff::Vector3D& pos, MoverPtr mech)
{
	Transport& t = transports[commanderID];
	t.vehicle = vehicle;
	t.pos = pos;
	t.delivered = false;
	if (!t.craft) {
		fprintf(stderr, "[support] vehicle %ld called\n", vehicle);
		MakeCraft(t);
		if (t.isRecovery())
			t.mech = mech;
	}
	if (commanderID == Commander::home->getId())
		if (const VehicleInfo* info = InfoOf(vehicle))
			soundSystem->playSupportSample(info->sound);

	Stuff::Vector3D at = pos;
	if (t.isRecovery() && t.mech && t.mech->appearance)
		at = t.mech->appearance->getNodeNamePosition("cockpit");	// over the fallen 'Mech
	soundSystem->playDigitalSample(t.isRecovery() ? SALVAGE_CRAFT : VTOL_ANIMATE, at);
	eye->update();
	PlaceCraft(t, at);
	t.craft->setGesture(t.isRecovery() ? LANDING : 0);
	StartEffect(t, t.dustCloud);

	if (IsLocalPlayer(commanderID))
		ControlGui::instance->disableAllVehicleButtons();
}

// Out of sight: the palette is free again
void Remove (long commanderID)
{
	Transport& t = transports[commanderID];
	fprintf(stderr, "[support] transport of commander %ld gone\n", commanderID);
	delete t.craft;
	t.craft = NULL;
	KillEffect(t.dustCloud);
	KillEffect(t.recoveryBeam);
	if (IsLocalPlayer(commanderID))
		ControlGui::instance->unPressAllVehicleButtons();
}

// In LAN games the caller's machine says when, the host brings the vehicle in
void DropVehicle (long commanderID)
{
	Transport& t = transports[commanderID];
	t.delivered = true;
	soundSystem->playDigitalSample(VTOL_DROP, t.pos);
	if (MPlayer) {
		if (commanderID == Commander::home->getId())
			MPlayer->sendReinforcement(t.vehicle, t.droppedIndex, "noname", commanderID, t.pos, DROP);
		return;
	}
	t.dropped = BringIn(t.vehicle, commanderID, t.pos);
	if (t.dropped)
		fprintf(stderr, "[support] vehicle %ld arrived\n", t.vehicle);
}

// The dropped vehicle starts once the VTOL is out of its way (LAN: the host
// starts it; every machine hears of it)
void StartDropped (Transport& t)
{
	if (MPlayer) {
		if (MPlayer->isServer() && (t.droppedIndex >= 0) && MPlayer->moverRoster[t.droppedIndex]) {
			TacticalOrder order;
			order.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_POWERUP, true);
			order.pack(NULL, NULL);
			MPlayer->moverRoster[t.droppedIndex]->handleTacticalOrder(order);
		}
		t.droppedIndex = -1;
	}
	else if (t.dropped) {
		t.dropped->getPilot()->orderPowerUp(true, ORDER_ORIGIN_SELF);
		t.dropped = NULL;
	}
}

// The 'Mech stands again, under a new pilot of the commander who called
void FinishRecovery (long commanderID)
{
	Transport& t = transports[commanderID];
	MoverPtr mech = t.mech;
	if (!mech || t.delivered || mech->isDestroyed())
		return;

	//STAY in recover until its done.  I know it shouldn't be possible but trust me, its happening.
	while (mech->recover() == false)
		;

	if (mech->isDisabled()) {
		mech->setStatus(OBJECT_STATUS_SHUTDOWN, true);
		mech->getSensorSystem()->broken = false;
		mech->timeLeft = 1.0f;
		mech->exploding = false;
	}
	char* pilot = MPlayer ? t.pilotName : (char*)LogisticsData::instance->getBestPilot(mech->tonnage);
	mission->tradeMover(mech, Commander::commanders[commanderID]->getTeam()->getId(), commanderID, pilot, "pbrain");
	t.delivered = true;
	fprintf(stderr, "[support] mech recovered\n");
	mech->getPilot()->orderPowerUp(true, ORDER_ORIGIN_SELF);
}

void AskRecovery (long commanderID)
{
	Transport& t = transports[commanderID];
	if (!MPlayer)
		FinishRecovery(commanderID);
	else if ((commanderID == Commander::home->getId()) && !t.askedRecovery) {
		// Asked once; every machine finishes the recovery when the host says so
		MPlayer->sendReinforcement(t.vehicle, t.mech->netRosterIndex, t.pilotName, commanderID, t.pos, RECOVERED);
		t.askedRecovery = true;
	}
}

// The 'Mech was destroyed before it could be recovered: the points come back
void RefundRecovery (long commanderID)
{
	const int cost = 10000;
	if (!MPlayer)
		LogisticsData::instance->addResourcePoints(cost);
	else if (MPlayer->isServer())
		MPlayer->sendResourcePoints(commanderID, cost);
}

Flight FlightOf (const Transport& t)
{
	Flight f;
	f.recoveryTeam = t.isRecovery();
	f.frame = t.craft->currentFrame;
	f.gesture = t.craft->getCurrentGestureId();
	f.inTransition = t.craft->getInTransition();
	f.delivered = t.delivered;
	f.mechLost = !t.mech || t.mech->isDestroyed();
	f.recoverTimeOver = scenarioTime > t.hoverStart + Mover::recoverTime;
	return f;
}

void UpdateTransport (long commanderID)
{
	Transport& t = transports[commanderID];
	switch (NextStep(FlightOf(t))) {
		case FLY_ON:
			break;
		case DROP_VEHICLE:
			DropVehicle(commanderID);
			break;
		case START_RECOVERY:
			t.craft->setGesture(HOVERING);
			t.hoverStart = scenarioTime;
			StartEffect(t, t.recoveryBeam);
			soundSystem->playDigitalSample(RADAR_HUM, t.craft->position, false);
			break;
		case RECOVER_MECH:
			AskRecovery(commanderID);
			break;
		case FLY_AWAY:
			t.craft->setGesture(LEAVING);
			break;
		case GONE:
			if (!t.isRecovery())
				StartDropped(t);
			else if (!t.delivered)
				RefundRecovery(commanderID);
			Remove(commanderID);
			return;
	}
	UpdateEffect(t, t.dustCloud);
	UpdateEffect(t, t.recoveryBeam);
	t.craft->recalcBounds();
	t.craft->update();			//Must update even if not on screen!
}

} // namespace

//---------------------------------------------------------------------------

void Reset ()
{
	for (Transport& t : transports)
		t = Transport();
}

bool InTheAir (long commanderID)
{
	return transports[commanderID].craft != NULL;
}

void Call (long vehicle, const Stuff::Vector3D& pos, Mover* mech)
{
	if (!MPlayer && !replay::SupportPower("support vehicle"))
		return;
	const long home = Commander::home->getId();
	if (!MPlayer)
		FlyIn(home, vehicle, pos, mech);
	else if (vehicle != RECOVERY_TEAM)
		MPlayer->sendReinforcement(vehicle, 255, "noone", home, pos, CALL);
	else if (mech) {
		const char* pilot = LogisticsData::instance->getBestPilot(mech->tonnage);
		MPlayer->sendReinforcement(vehicle, mech->netRosterIndex, pilot, home, pos, CALL_RECOVERY);
	}
}

void CarryOut (int stage, long vehicle, long commanderID, const Stuff::Vector3D& pos, long rosterIndex,
	const char* pilotName)
{
	Transport& t = transports[commanderID];
	const bool inMission = MissionInterfaceManager::instance() != NULL;
	switch (stage) {
		case CALL:
			t.droppedIndex = -1;
			if (inMission)
				FlyIn(commanderID, vehicle, pos, NULL);
			break;
		case DROP:
			if (MoverPtr mover = BringIn(vehicle, commanderID, pos))
				t.droppedIndex = mover->getNetRosterIndex();	// started when the VTOL is gone
			break;
		case CALL_RECOVERY:
			if ((rosterIndex < 0) || (rosterIndex >= MAX_MULTIPLAYER_MOVERS) || !MPlayer->moverRoster[rosterIndex])
				break;
			t.askedRecovery = false;
			S_snprintf(t.pilotName, sizeof(t.pilotName), "%.15s", pilotName);
			if (inMission)
				FlyIn(commanderID, vehicle, pos, MPlayer->moverRoster[rosterIndex]);
			break;
		case RECOVERED:
			if (inMission)
				FinishRecovery(commanderID);
			break;
		default:
			break;
	}
}

void Update (bool paused)
{
	for (long i = 0; i < MAX_TEAMS; i++) {
		Transport& t = transports[i];
		if (!t.craft)
			continue;
		if (!paused || MPlayer) {
			UpdateTransport(i);
			continue;
		}
		// Paused: drawn where it is
		const long frame = t.craft->currentFrame;
		t.craft->recalcBounds();
		t.craft->update();
		t.craft->currentFrame = frame;
	}
}

void Draw ()
{
	for (Transport& t : transports) {
		if (!t.craft)
			continue;
		t.craft->render();
		t.craft->renderShadows();
		DrawEffect(t, t.dustCloud);
		DrawEffect(t, t.recoveryBeam);
	}
}

Mover* BringIn (long vehicle, long commanderID, const Stuff::Vector3D& pos)
{
	const VehicleInfo* info = InfoOf(vehicle);
	if (!info)
		STOP(("support::BringIn: no vehicle %ld", vehicle));

	MoverInitData data;
	memset(&data, 0, sizeof(data));
	strcpy(data.pilotFileName, info->pilot);
	strcpy(data.brainFileName, "pbrain");
	data.controlType = 2;
	data.controlDataType = 2;
	data.rosterIndex = 255;
	data.objNumber = vehicle;
	data.position = pos;
	data.rotation = 0;
	data.teamID = Commander::commanders[commanderID]->team->getId();
	data.commanderID = commanderID;
	data.active = 1;
	data.exists = true;
	data.capturable = 0;
	unsigned long base = prefs.baseColor, highlight = prefs.highlightColor;
	if (MPlayer)
		if (MC2Player* player = MPlayer->getPlayerInfo(commanderID)) {
			base = MPlayer->colors[player->baseColor[BASECOLOR_TEAM]];
			highlight = MPlayer->colors[player->stripeColor];
		}
	data.baseColor = paintColorFromArgb(base);
	data.highlightColor1 = data.highlightColor2 = paintColorFromArgb(highlight);

	if (MPlayer)
		MPlayer->nextSpawnVehicle = (short)vehicle;		// its roster slot remembers it, for a player who rejoins
	const long moverId = mission->addMover(&data);
	if (MPlayer)
		MPlayer->nextSpawnVehicle = -1;
	if ((moverId == -1) || (moverId == 0))
		return NULL;
	MoverPtr mover = (MoverPtr)ObjectManager->get(moverId);
	if (!mover)
		return NULL;

	//Start the helicopters landed!!
	if (mover->getMoveType() == MOVETYPE_AIR)
		mover->startShutDown();
	if (!MPlayer)
		mover->setLocalMoverId(0);
	//Somehow this is set during a quickLoad?
	mover->disableThisFrame = false;
	return mover;
}

//---------------------------------------------------------------------------
// Quick saves (single player only)

void Save (FitIniFile* file)
{
	const Transport& t = transports[Commander::home->getId()];
	if (!t.craft)
		return;
	file->writeBlock("VTOLData");
	file->writeIdFloat("VtolPosX", t.pos.x);
	file->writeIdFloat("VtolPosY", t.pos.y);
	file->writeIdFloat("VtolPosZ", t.pos.z);
	file->writeIdLong("VehicleID", t.vehicle);
	file->writeIdLong("SalvageMechWID", t.mech ? t.mech->getWatchID() : 0);
	file->writeIdLong("VTOLFrame", t.craft->currentFrame);
	file->writeIdLong("VTOLGesture", t.craft->getCurrentGestureId());
	file->writeIdBoolean("Delivered", t.delivered);
	file->writeIdLong("DroppedWID", t.dropped ? t.dropped->getWatchID() : 0);
	file->writeIdFloat("HoverStart", t.hoverStart);
}

void Load (FitIniFile* file)
{
	if (file->seekBlock("VTOLData") != NO_ERR)
		return;
	Transport& t = transports[Commander::home->getId()];
	file->readIdFloat("VtolPosX", t.pos.x);
	file->readIdFloat("VtolPosY", t.pos.y);
	file->readIdFloat("VtolPosZ", t.pos.z);
	file->readIdLong("VehicleID", t.vehicle);
	MakeCraft(t);

	long mechWID = 0;
	file->readIdLong("SalvageMechWID", mechWID);
	t.mech = (MoverPtr)ObjectManager->getByWatchID(mechWID);

	long gesture = 0;
	file->readIdLong("VTOLGesture", gesture);
	t.craft->setGesture(gesture);	// starts the gesture at its first frame
	long frame = 0;
	if (file->readIdLong("VTOLFrame", frame) == NO_ERR)
		t.craft->currentFrame = frame;

	// older saves lack these: they left a transport on its way out aside
	if (file->readIdBoolean("Delivered", t.delivered) != NO_ERR)
		t.delivered = false;
	long droppedWID = 0;
	file->readIdLong("DroppedWID", droppedWID);
	t.dropped = droppedWID ? (MoverPtr)ObjectManager->getByWatchID(droppedWID) : NULL;
	file->readIdFloat("HoverStart", t.hoverStart);

	soundSystem->playDigitalSample(t.isRecovery() ? SALVAGE_CRAFT : VTOL_ANIMATE, t.pos);
	PlaceCraft(t, t.pos);
	StartEffect(t, t.dustCloud);
	ControlGui::instance->disableAllVehicleButtons();
}

} // namespace support
