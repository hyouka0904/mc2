// SPDX-License-Identifier: GPL-3.0-only
// Replays and state hashes (M8 A2); see replay.h.

#include "replay.h"

#include "gameos.hpp"
#include "mc2_version.h"
#include "mclib.h"
#include "gamecam.h"
#include "mission.h"
#include "mover.h"
#include "objmgr.h"
#include "tacordr.h"
#include "warrior.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <type_traits>
#include <vector>

extern long turn;
extern float frameLength;

namespace replay {
namespace {

const int kFileVersion = 1;
const long kHashEvery = 60;

enum class Mode { Off, Record, Replay };
Mode g_mode = Mode::Off;
std::string g_path;
bool g_check = false;     // -replay-check
FILE* g_out = NULL;       // recording
bool g_inStep = false;    // inside Mission::update
bool g_injecting = false; // replay: the order comes from the file
bool g_inInterface = false; // inside the interface update (the player's input)
int g_nested = 0;         // inside a recorded order (do not record its parts)
bool g_livePaused = false;
bool g_started = false;   // the mission loaded
long g_lastTick = 0;      // recording: the last step begun and its state
uint64_t g_lastHash = 0;

struct Entry {
	char kind = 0;  // o q x l r w c p u h e
	long tick = 0;
	uint32_t wid = 0;
	long priority = 0;
	bool flag = false;
	std::vector<uint32_t> fields; // order
	uint64_t hash = 0;
	std::string text;
};

// replay
std::string g_mission;
uint32_t g_seed = 0;
uint32_t g_step = 0; // frameLength bits
std::vector<Entry> g_entries;
size_t g_next = 0;
bool g_paused = false;
long g_endTick = -1;
long g_checks = 0;
long g_diverged = -1;
bool g_warnedSupport = false;
bool g_finished = false;
std::vector<uint32_t> g_camera;         // before the interface update
std::vector<uint32_t> g_recordedCamera; // replay: what the player made of it this step
bool g_freeCamera = false;              // replay: the viewer took the camera
int g_width = 0, g_height = 0;          // replay: the recording's screen

uint32_t bits(float f)
{
	uint32_t u;
	memcpy(&u, &f, 4);
	return u;
}

float fromBits(uint32_t u)
{
	float f;
	memcpy(&f, &u, 4);
	return f;
}

// Every field of a TacticalOrder in a fixed order, as 32-bit words
template <class F> void visit(TacticalOrder& t, F&& f)
{
	f(t.id); f(t.time); f(t.delayedTime); f(t.lastTime); f(t.unitOrder); f(t.subOrder);
	f(t.origin); f(t.code);
	TacOrderMoveParams& m = t.moveParams;
	f(m.wayPath.numPoints); f(m.wayPath.curPoint);
	for (float& p : m.wayPath.points) f(p);
	for (unsigned char& c : m.wayPath.mode) f(c);
	f(m.faceObject); f(m.wait); f(m.mode); f(m.escapeTile); f(m.jump); f(m.fromArea); f(m.keepMoving);
	TacOrderAttackParams& a = t.attackParams;
	f(a.type); f(a.method); f(a.range); f(a.tactic); f(a.aimLocation); f(a.pursue); f(a.obliterate);
	f(a.targetPoint.x); f(a.targetPoint.y); f(a.targetPoint.z);
	f(t.targetWID); f(t.targetObjectClass); f(t.selectionIndex); f(t.stage); f(t.statusCode);
	f(t.lastMoveGoal.x); f(t.lastMoveGoal.y); f(t.lastMoveGoal.z);
	f(t.pointLocalMoverId); f(t.groupFlags); f(t.data[0]); f(t.data[1]);
}

template <class Data> std::vector<uint32_t> pack(const Data& data)
{
	Data t = data;
	std::vector<uint32_t> out;
	visit(t, [&](auto& v) {
		using T = std::decay_t<decltype(v)>;
		if constexpr (std::is_same_v<T, float>)
			out.push_back(bits(v));
		else
			out.push_back((uint32_t)(int64_t)v);
	});
	return out;
}

template <class Data> bool unpack(const std::vector<uint32_t>& in, Data& t)
{
	size_t i = 0;
	bool ok = true;
	visit(t, [&](auto& v) {
		using T = std::decay_t<decltype(v)>;
		if (i >= in.size()) {
			ok = false;
			return;
		}
		const uint32_t w = in[i++];
		if constexpr (std::is_same_v<T, float>)
			v = fromBits(w);
		else if constexpr (std::is_same_v<T, bool>)
			v = w != 0;
		else if constexpr (std::is_enum_v<T>)
			v = (T)(int32_t)w;
		else if constexpr (std::is_signed_v<T>)
			v = (T)(int32_t)w;
		else
			v = (T)w;
	});
	return ok && i == in.size();
}

template <class F> void visit(CameraPose& c, F&& f)
{
	f(c.x); f(c.y); f(c.z); f(c.goalZ); f(c.shiftZ); f(c.rotation); f(c.worldRotation); f(c.tilt);
	f(c.altitude); f(c.altitudeDesired); f(c.scaleFactor); f(c.fov); f(c.cosHalfFOV);
	f(c.target); f(c.endMovie);
}

GameCamera* camera()
{
	return (GameCamera*)eye;
}

// The step an order given now is carried out in: during Mission::update
// this step, between steps (a bot) the next one
long orderTick()
{
	return g_inStep ? turn : turn + 1;
}

void writeOrder(char kind, long tick, uint32_t wid, long priority, bool flag, const TacticalOrder& order)
{
	fprintf(g_out, "%c %ld %u %ld %d", kind, tick, wid, priority, flag ? 1 : 0);
	for (uint32_t w : pack(order))
		fprintf(g_out, " %x", w);
	fputc('\n', g_out);
	fflush(g_out);
}

void readFields(char* p, std::vector<uint32_t>& fields)
{
	for (;;) {
		while (*p == ' ')
			p++;
		if (!*p)
			return;
		fields.push_back((uint32_t)strtoul(p, &p, 16));
	}
}

bool load(const char* path)
{
	FILE* f = fopen(path, "rb");
	if (!f) {
		fprintf(stderr, "[replay] cannot open %s\n", path);
		return false;
	}
	char line[4096];
	bool header = false;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = 0;
		char* p = line;
		if (!header) {
			int v = 0;
			if (sscanf(p, "MC2REPLAY %d", &v) != 1 || v != kFileVersion) {
				fprintf(stderr, "[replay] %s is not a replay of version %d\n", path, kFileVersion);
				fclose(f);
				return false;
			}
			header = true;
			continue;
		}
		if (!strncmp(p, "mission ", 8)) {
			g_mission = p + 8;
			continue;
		}
		if (!strncmp(p, "version ", 8)) {
			if (strcmp(p + 8, MC2_VERSION))
				fprintf(stderr, "[replay] recorded with %s, this is %s: it may differ\n", p + 8, MC2_VERSION);
			continue;
		}
		if (sscanf(p, "seed %x", &g_seed) == 1 || sscanf(p, "step %x", &g_step) == 1 ||
		    sscanf(p, "screen %d %d", &g_width, &g_height) == 2)
			continue;
		Entry e;
		e.kind = p[0];
		char* end = NULL;
		e.tick = strtol(p + 1, &end, 10);
		p = end;
		switch (e.kind) {
		case 'o':
		case 'q':
			e.wid = (uint32_t)strtoul(p, &p, 10);
			e.priority = strtol(p, &p, 10);
			e.flag = strtol(p, &p, 10) != 0;
			readFields(p, e.fields);
			break;
		case 'c':
			readFields(p, e.fields);
			break;
		case 'x':
		case 'l':
		case 'r':
		case 'w':
			e.wid = (uint32_t)strtoul(p, &p, 10);
			e.flag = strtol(p, &p, 10) != 0;
			break;
		case 'p':
			e.flag = strtol(p, &p, 10) != 0;
			break;
		case 'u':
			while (*p == ' ')
				p++;
			e.text = p;
			break;
		case 'h':
		case 'e':
			e.hash = strtoull(p, &p, 16);
			break;
		default:
			continue;
		}
		g_entries.push_back(e);
		if (e.kind == 'e')
			g_endTick = e.tick;
	}
	fclose(f);
	if (g_mission.empty()) {
		fprintf(stderr, "[replay] %s names no mission\n", path);
		return false;
	}
	return true;
}

MechWarriorPtr pilotOf(uint32_t wid)
{
	GameObjectPtr o = ObjectManager ? ObjectManager->getByWatchID(wid) : NULL;
	return (o && o->isMover()) ? ((MoverPtr)o)->getPilot() : NULL;
}

void apply(const Entry& e)
{
	switch (e.kind) {
	case 'o':
	case 'q': {
		TacticalOrder t;
		GameObjectPtr o = ObjectManager->getByWatchID(e.wid);
		if (!unpack(e.fields, t) || !o || !o->isMover()) {
			fprintf(stderr, "[replay] step %ld: order for unit %u cannot be given\n", e.tick, e.wid);
			return;
		}
		g_injecting = true;
		if (e.kind == 'o')
			((MoverPtr)o)->handleTacticalOrder(t, e.priority, e.flag);
		else if (MechWarriorPtr pilot = ((MoverPtr)o)->getPilot())
			pilot->addQueuedTacOrder(t);
		g_injecting = false;
		break;
	}
	case 'x':
	case 'l':
		if (MechWarriorPtr pilot = pilotOf(e.wid)) {
			g_injecting = true;
			if (e.kind == 'x')
				pilot->setExecutingQueue(e.flag);
			else
				pilot->setTacOrderQueueLooping(e.flag);
			g_injecting = false;
		}
		break;
	case 'r':
		if (MechWarriorPtr pilot = pilotOf(e.wid)) {
			g_injecting = true;
			pilot->executeTacOrderQueue();
			g_injecting = false;
		}
		break;
	case 'w':
		if (GameObjectPtr o = ObjectManager->get((GameObjectHandle)e.wid))
			o->getWatchID();
		break;
	case 'c':
		g_recordedCamera = e.fields;
		break;
	case 'p':
		g_paused = e.flag;
		break;
	case 'u':
		if (!g_warnedSupport)
			fprintf(stderr, "[replay] step %ld: the recording used %s, which replays do not repeat: the game can differ from here\n",
			        e.tick, e.text.c_str());
		g_warnedSupport = true;
		break;
	case 'h':
	case 'e': {
		const uint64_t h = StateHash();
		g_checks++;
		if (h != e.hash && g_diverged < 0) {
			g_diverged = e.tick;
			fprintf(stderr, "[replay] diverged at step %ld: state %016llx, recorded %016llx\n", e.tick,
			        (unsigned long long)h, (unsigned long long)e.hash);
		}
		if (e.kind == 'e')
			Finish("end of the recording");
		break;
	}
	}
}

} // namespace

// A bare file name means <user dir>/replays/<name>: the bug report bundle
// (mc2 -report) takes the newest replays from there.
static bool FileExistsReplay(const char* path)
{
	FILE* f = fopen(path, "rb");
	if (f)
		fclose(f);
	return f != NULL;
}

static std::string inReplaysFolder(const char* name)
{
	if (strchr(name, '/') || strchr(name, '\\'))
		return name;
	char user[1024];
	if (!gos_GetUserDataDirectory(user, sizeof(user)))
		return name;
	const std::string dir = std::string(user) + "/replays";
	gos_CreateDirectory(dir.c_str());
	return dir + "/" + name;
}

bool ParseArg(int argc, char** argv, int& i, char* missionName, bool& startMission)
{
	const char* a = argv[i];
	if (!strcmp(a, "-replay-check")) {
		g_check = true;
		return true;
	}
	const bool rec = !strcmp(a, "-record");
	if (!rec && strcmp(a, "-replay"))
		return false;
	if (i + 1 >= argc) {
		fprintf(stderr, "[replay] %s needs a file name\n", a);
		return true;
	}
	g_path = argv[++i];
	if (rec || !FileExistsReplay(g_path.c_str()))
		g_path = inReplaysFolder(g_path.c_str());
	if (rec) {
		g_mode = Mode::Record;
		return true;
	}
	if (!load(g_path.c_str())) {
		g_entries.clear();
		return true;
	}
	g_mode = Mode::Replay;
	strncpy(missionName, g_mission.c_str(), 1023);
	missionName[1023] = 0;
	startMission = true;
	fprintf(stderr, "[replay] %s: mission %s, %zu entries\n", g_path.c_str(), g_mission.c_str(), g_entries.size());
	return true;
}

bool Recording()
{
	return g_mode == Mode::Record && g_out;
}

bool Replaying()
{
	return g_mode == Mode::Replay;
}

void MissionLoading(const char* missionName)
{
	if (g_mode == Mode::Replay) {
		gos_SetRandomState(g_seed);
		g_started = true;
		return;
	}
	if (g_mode != Mode::Record || g_out)
		return;
	g_out = fopen(g_path.c_str(), "wb");
	if (!g_out) {
		fprintf(stderr, "[replay] cannot write %s\n", g_path.c_str());
		g_mode = Mode::Off;
		return;
	}
	g_started = true;
	fprintf(g_out, "MC2REPLAY %d\nversion %s\nmission %s\nseed %x\n", kFileVersion, MC2_VERSION, missionName,
	        gos_GetRandomState());
	fflush(g_out);
	fprintf(stderr, "[replay] recording to %s\n", g_path.c_str());
}

void BeforeInterface()
{
	g_inStep = true;
	if (!g_started)
		return;
	if (turn == 1) {
		if (Recording()) {
			fprintf(g_out, "step %x\nscreen %d %d\n", bits(frameLength), (int)Environment.screenWidth,
			        (int)Environment.screenHeight);
		} else if (Replaying() && g_step && g_step != bits(frameLength)) {
			fprintf(stderr, "[replay] recorded with logic steps of %.4f s, this game runs %.4f s: start it like the recording "
			        "(with or without -fixedstep)\n", fromBits(g_step), frameLength);
		}
		if (Replaying() && g_width && (g_width != Environment.screenWidth || g_height != Environment.screenHeight))
			fprintf(stderr, "[replay] recorded at %dx%d, this game runs at %dx%d: what is in view differs, so the game can\n",
			        g_width, g_height, (int)Environment.screenWidth, (int)Environment.screenHeight);
	}
	if (Recording()) {
		// every step: the end line repeats the last one
		g_lastTick = turn;
		g_lastHash = StateHash();
		if (turn % kHashEvery == 0) {
			fprintf(g_out, "h %ld %016llx\n", turn, (unsigned long long)g_lastHash);
			fflush(g_out);
		}
	}
	if (Replaying() && !g_finished) {
		while (g_next < g_entries.size() && g_entries[g_next].tick < turn)
			g_next++; // recorded for a step this game did not run
		while (g_next < g_entries.size() && g_entries[g_next].tick == turn && !g_finished)
			apply(g_entries[g_next++]);
	}
	g_camera = pack(camera()->getPose());
	g_inInterface = true;
}

// What is in view changes the simulation (where shots start and hit, when a
// withdrawing unit goes), so the camera the player moved is part of the game
void interfaceMovedCamera()
{
	const std::vector<uint32_t> now = pack(camera()->getPose());
	if (Recording() && now != g_camera) {
		fprintf(g_out, "c %ld", turn);
		for (uint32_t w : now)
			fprintf(g_out, " %x", w);
		fprintf(g_out, "\n");
	}
	if (!Replaying() || g_finished || g_freeCamera)
		return;
	const std::vector<uint32_t> recorded = g_recordedCamera.empty() ? g_camera : g_recordedCamera;
	g_recordedCamera.clear();
	if (now == recorded)
		return;
	if (!g_check && now != g_camera) {
		g_freeCamera = true;
		fprintf(stderr, "[replay] step %ld: the viewer moved the camera, the game can differ from here\n", turn);
		return;
	}
	CameraPose pose;
	if (unpack(recorded, pose))
		camera()->setPose(pose);
}

void AfterInterface(bool p)
{
	g_inInterface = false;
	if (g_started)
		interfaceMovedCamera();
	if (!Recording())
		return;
	if (p != g_livePaused) {
		g_livePaused = p;
		fprintf(g_out, "p %ld %d\n", turn, p ? 1 : 0);
		fflush(g_out);
	}
}

void EndStep()
{
	g_inStep = false;
}

void Finish(const char* why)
{
	if (Recording()) {
		fprintf(g_out, "e %ld %016llx\n", g_lastTick, (unsigned long long)g_lastHash);
		fclose(g_out);
		g_out = NULL;
		g_mode = Mode::Off;
		fprintf(stderr, "[replay] recording ended (%s) at step %ld\n", why, turn);
		return;
	}
	if (!Replaying() || g_finished)
		return;
	g_finished = true;
	const bool complete = g_endTick < 0 || turn >= g_endTick;
	if (!complete)
		fprintf(stderr, "[replay] stopped (%s) at step %ld, the recording goes on to step %ld\n", why, turn, g_endTick);
	else if (g_diverged < 0)
		fprintf(stderr, "[replay] finished (%s) at step %ld: %ld state checks, all matched\n", why, turn, g_checks);
	else
		fprintf(stderr, "[replay] finished (%s) at step %ld: diverged at step %ld (%ld checks)\n", why, turn, g_diverged,
		        g_checks);
	if (g_check)
		exit(complete && g_diverged < 0 && g_checks > 0 ? 0 : 3);
}

OrderScope::OrderScope(Mover* mover, const TacticalOrder& order, long priority, bool queue)
{
	if (order.origin != ORDER_ORIGIN_PLAYER)
		return;
	if (Replaying()) {
		allowed = g_injecting;
		return;
	}
	if (Recording() && !g_nested)
		writeOrder('o', orderTick(), mover->getWatchID(), priority, queue, order);
	// handleTacticalOrder may queue it: that is part of this order
	g_nested++;
	counted = true;
}

OrderScope::~OrderScope()
{
	if (counted)
		g_nested--;
}

bool QueuedOrder(MechWarrior* pilot, const TacticalOrder& order)
{
	if (order.origin != ORDER_ORIGIN_PLAYER)
		return true;
	if (Replaying())
		return g_injecting || g_nested;
	if (Recording() && !g_nested && pilot->getVehicle())
		writeOrder('q', orderTick(), pilot->getVehicle()->getWatchID(), 0, false, order);
	return true;
}

bool QueueSwitch(MechWarrior* pilot, int kind, bool setting)
{
	if (Replaying())
		return g_injecting || g_nested;
	if (Recording() && !g_nested && pilot->getVehicle()) {
		fprintf(g_out, "%c %ld %u %d\n", (char)kind, orderTick(), (uint32_t)pilot->getVehicle()->getWatchID(), setting ? 1 : 0);
		fflush(g_out);
	}
	return true;
}

bool QueueRun(MechWarrior* pilot)
{
	if (!g_inInterface)
		return true; // the pilot's own update
	if (Replaying())
		return g_injecting;
	if (Recording() && !g_nested && pilot->getVehicle()) {
		fprintf(g_out, "r %ld %u 0\n", orderTick(), (uint32_t)pilot->getVehicle()->getWatchID());
		fflush(g_out);
	}
	return true;
}

bool GivesWatchId(GameObject* obj)
{
	if (!mission || !mission->isActive() || (g_inStep && !g_inInterface))
		return true; // loading, or the simulation: the same in every game
	if (Replaying())
		return g_finished;
	if (Recording()) {
		fprintf(g_out, "w %ld %u 0\n", orderTick(), (uint32_t)obj->getHandle());
		fflush(g_out);
	}
	return true;
}

bool SupportPower(const char* what)
{
	if (Replaying())
		return false;
	if (Recording()) {
		fprintf(g_out, "u %ld %s\n", orderTick(), what);
		fflush(g_out);
	}
	return true;
}

bool SimPaused(bool live)
{
	return Replaying() ? g_paused : live;
}

uint64_t StateHash()
{
	uint64_t h = 1469598103934665603ull;
	auto mix = [&](uint32_t v) {
		for (int i = 0; i < 4; i++) {
			h ^= (v >> (i * 8)) & 0xff;
			h *= 1099511628211ull;
		}
	};
	mix(bits(scenarioTime));
	mix(gos_GetRandomState());
	if (!ObjectManager)
		return h;
	mix((uint32_t)ObjectManager->getNumMovers());
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m)
			continue;
		const Stuff::Vector3D p = m->getPosition();
		mix(m->getWatchID(false));
		mix(bits(p.x));
		mix(bits(p.y));
		mix(bits(p.z));
		mix(bits(m->getRotation()));
		mix((m->isDestroyed() ? 1 : 0) | (m->isDisabled() ? 2 : 0));
		for (long a = 0; a < m->numArmorLocations; a++)
			mix(bits(m->armor[a].curArmor));
		for (long b = 0; b < m->numBodyLocations; b++)
			mix(bits(m->body[b].curInternalStructure));
		MechWarriorPtr pilot = m->getPilot();
		mix((pilot && pilot->getCurTacOrder()) ? (uint32_t)pilot->getCurTacOrder()->code : 0xffffffffu);
	}
	for (long i = 0; i < ObjectManager->numBuildings; i++)
		if (GameObjectPtr b = ObjectManager->getBuilding(i))
			mix(bits(b->getDamage()));
	for (long i = 0; i < ObjectManager->numTurrets; i++)
		if (GameObjectPtr t = (GameObjectPtr)ObjectManager->getTurret(i))
			mix(bits(t->getDamage()));
	return h;
}

} // namespace replay
