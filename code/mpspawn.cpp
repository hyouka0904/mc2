// SPDX-License-Identifier: GPL-3.0-only
// Multiplayer spawn zones: the host hands each player a random drop zone of
// the map, keeping away from turrets that start without a team (they fire at
// every player until their control building is captured, see turret.cpp).
//
// The map's .fit lists the drop zones (Parts, one group per CommanderId).
// The turrets come from the terrain object packet of the map's .pak, and
// their class and reach from object2.pak; both are read here because the
// mission is not loaded yet when the host decides.

#include "mclib.h"
#include "mpspawn.h"
#include "dobjtype.h"
#include "paths.h"
#include "mathfunc.h"

#include <cmath>
#include <cstring>
#include <map>
#include <vector>



namespace {

struct Point {
    float x = 0.f, y = 0.f;
};

// Centre of each drop zone (index = CommanderId of its parts).
std::vector<Point> readZones(const char* missionName)
{
    std::vector<Point> zones;
    FullPathFileName name;
    name.init(missionPath, missionName, ".fit");
    FitIniFile file;
    if (file.open(name) != NO_ERR)
        return zones;
    unsigned long numParts = 0;
    if (file.seekBlock("Parts") != NO_ERR || file.readIdULong("NumParts", numParts) != NO_ERR) {
        file.close();
        return zones;
    }
    // M3: a map made for a new mode also holds its enemy force
    // (PlayerPart = FALSE); only the players' parts mark drop zones there.
    char gameMode[32] = "";
    const bool modeMap = file.seekBlock("MissionSettings") == NO_ERR &&
                         file.readIdString("GameMode", gameMode, 31) == NO_ERR && gameMode[0];
    std::vector<Point> sum(MAX_MC_PLAYERS);
    std::vector<int> count(MAX_MC_PLAYERS, 0);
    for (unsigned long i = 1; i <= numParts; ++i) {
        char block[32];
        snprintf(block, sizeof(block), "Part%lu", i);
        if (file.seekBlock(block) != NO_ERR)
            continue;
        bool playerPart = true;
        if (modeMap && file.readIdBoolean("PlayerPart", playerPart) == NO_ERR && !playerPart)
            continue;
        char cid = -1;
        if (file.readIdChar("CommanderId", cid) != NO_ERR) {
            long l = -1;
            if (file.readIdLong("CommanderId", l) != NO_ERR)
                continue;
            cid = (char)l;
        }
        float x = 0.f, y = 0.f;
        if (cid < 0 || cid >= MAX_MC_PLAYERS || file.readIdFloat("PositionX", x) != NO_ERR ||
            file.readIdFloat("PositionY", y) != NO_ERR)
            continue;
        sum[cid].x += x;
        sum[cid].y += y;
        count[cid]++;
    }
    file.close();
    for (int i = 0; i < MAX_MC_PLAYERS && count[i]; ++i) {
        Point p;
        p.x = sum[i].x / count[i];
        p.y = sum[i].y / count[i];
        zones.push_back(p);
    }
    return zones;
}

struct TurretInfo {
    bool turret = false;
    float reach = 0.f;
};

// Class and reach of an object type from object2.pak.
TurretInfo readType(PacketFile& objects, long type)
{
    TurretInfo info;
    if (type <= 0 || type >= objects.getNumPackets() || objects.seekPacket(type) != NO_ERR)
        return info;
    FitIniFile fit;
    if (fit.open(&objects, objects.getPacketSize()) != NO_ERR)
        return info;
    long cls = -1;
    if (fit.seekBlock("ObjectClass") == NO_ERR && fit.readIdLong("ObjectTypeNum", cls) == NO_ERR &&
        cls == TURRET_TYPE) {
        info.turret = true;
        // Turret::update fires inside the extent radius, which TurretType
        // sets from AttackRadius when that is given
        float reach = 0.f;
        if (fit.seekBlock("TurretData") == NO_ERR && fit.readIdFloat("AttackRadius", reach) == NO_ERR && reach > 0.f)
            info.reach = reach;
        else if (fit.seekBlock("ObjectType") == NO_ERR && fit.readIdFloat("ExtentRadius", reach) == NO_ERR)
            info.reach = reach;
    }
    fit.close();
    return info;
}

// Turrets without a team: position and reach.
struct Turret {
    Point at;
    float reach;
};

std::vector<Turret> readNeutralTurrets(const char* missionName)
{
    std::vector<Turret> out;
    FullPathFileName mapName;
    mapName.init(missionPath, missionName, ".pak");
    PacketFile map;
    if (map.open(mapName) != NO_ERR)
        return out;
    FullPathFileName objName;
    objName.init(objectPath, "object2", ".pak");
    PacketFile objects;
    if (objects.open(objName) != NO_ERR) {
        map.close();
        return out;
    }
    // The terrain object packet: a count, then 40 bytes per object
    // (type, x, y, z, rotation, damage, team, parent, 2 x padding).
    std::map<long, TurretInfo> types;
    for (int p = 0; p < map.getNumPackets(); ++p) {
        if (map.seekPacket(p) != NO_ERR)
            continue;
        const int size = map.getPacketSize();
        if (size < 44 || (size - 4) % 40 != 0)
            continue;
        std::vector<unsigned char> buf(size);
        map.readPacket(p, buf.data());
        int count = 0;
        memcpy(&count, buf.data(), 4);
        if (count <= 0 || 4 + 40 * count != size)
            continue;
        bool plausible = true;
        std::vector<Turret> found;
        for (int i = 0; i < count && plausible; ++i) {
            const unsigned char* r = buf.data() + 4 + 40 * i;
            int type, team;
            float x, y;
            memcpy(&type, r, 4);
            memcpy(&x, r + 4, 4);
            memcpy(&y, r + 8, 4);
            memcpy(&team, r + 24, 4);
            if (type < 0 || type >= objects.getNumPackets() || team < -1 || team >= MAX_TEAMS ||
                !std::isfinite(x) || !std::isfinite(y)) {
                plausible = false;
                break;
            }
            if (team != -1)
                continue;
            auto it = types.find(type);
            if (it == types.end())
                it = types.emplace(type, readType(objects, type)).first;
            if (it->second.turret) {
                Turret t;
                t.at.x = x;
                t.at.y = y;
                t.reach = it->second.reach;
                found.push_back(t);
            }
        }
        if (plausible) {
            out = found;
            break;
        }
    }
    objects.close();
    map.close();
    return out;
}

} // namespace

bool PickSpawnZones(const char* missionName, const char* const players, int numPlayers,
                    char dropZonesCID[MAX_MC_PLAYERS])
{
    for (int i = 0; i < MAX_MC_PLAYERS; ++i)
        dropZonesCID[i] = -1;
    const std::vector<Point> zones = readZones(missionName);
    if ((int)zones.size() < numPlayers || numPlayers <= 0)
        return false;
    const std::vector<Turret> turrets = readNeutralTurrets(missionName);

    // How far each zone is from the reach of the nearest neutral turret
    // (negative: inside it). Mechs stand around the centre, so keep a margin.
    const float kMargin = 400.f;
    std::vector<int> safe, risky;
    std::vector<float> clearance(zones.size(), 1e9f);
    for (size_t z = 0; z < zones.size(); ++z) {
        for (const Turret& t : turrets) {
            const float dx = zones[z].x - t.at.x, dy = zones[z].y - t.at.y;
            const float c = std::sqrt(dx * dx + dy * dy) - t.reach - kMargin;
            if (c < clearance[z])
                clearance[z] = c;
        }
        (clearance[z] > 0.f ? safe : risky).push_back((int)z);
    }
    // Random order among the safe zones; then the risky ones, farthest first
    for (int i = (int)safe.size() - 1; i > 0; --i) {
        const int j = (int)RandomNumber(i + 1);
        const int t = safe[i];
        safe[i] = safe[j];
        safe[j] = t;
    }
    for (size_t i = 1; i < risky.size(); ++i)
        for (size_t j = i; j > 0 && clearance[risky[j]] > clearance[risky[j - 1]]; --j) {
            const int t = risky[j];
            risky[j] = risky[j - 1];
            risky[j - 1] = t;
        }
    std::vector<int> order = safe;
    order.insert(order.end(), risky.begin(), risky.end());

    // Players in random order too, so nobody keeps a favourite zone
    std::vector<char> who(players, players + numPlayers);
    for (int i = numPlayers - 1; i > 0; --i) {
        const int j = (int)RandomNumber(i + 1);
        const char t = who[i];
        who[i] = who[j];
        who[j] = t;
    }
    for (int i = 0; i < numPlayers; ++i)
        dropZonesCID[order[i]] = who[i];
    fprintf(stderr, "[mp] spawn zones: %d zones, %d neutral turrets, %d clear of them; zones", (int)zones.size(),
            (int)turrets.size(), (int)safe.size());
    for (int i = 0; i < numPlayers; ++i)
        fprintf(stderr, " %d (%.0f)", order[i], clearance[order[i]] > 1e8f ? -1.f : clearance[order[i]]);
    fprintf(stderr, "\n");
    return true;
}

Stuff::Vector3D MPDropPosition(const Stuff::Vector3D* positions, long numPositions, long index)
{
    if (numPositions <= 0) {
        Stuff::Vector3D none;
        none.x = none.y = none.z = 0.f;
        return none;
    }
    if (index < numPositions)
        return positions[index];
    // eight to a ring, 110 apart per ring, round the zone's positions in turn
    const long extra = index - numPositions;
    Stuff::Vector3D at = positions[extra % numPositions];
    const long slot = extra / numPositions;
    const float angle = (float)(slot % 8) * 0.785398163f + (float)(slot / 8) * 0.392699082f;
    const float radius = 110.f * (float)(1 + slot / 8);
    at.x += radius * cosf(angle);
    at.y += radius * sinf(angle);
    return at;
}
