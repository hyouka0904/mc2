//===========================================================================//
// MPParameterScreen parts this port added to the multiplayer room: the game
// mode selector in the map row (F13) and the team's drops under the player
// list (new LAN modes). The rest of the room is mpparameterscreen.cpp.
//===========================================================================//

#include <algorithm>
#include "mpparameterscreen.h"
#include "userinput.h"
#include "../res/resource.h"
#include "multplyr.h"
#include "multplyr_wire.h"
#include "logisticsdata.h"
#include "gamesound.h"
#include "coop/coopconfig.h"
#include "coop/gamerules.h"
#include "coop/run_game.h"
#include "coop/synergy.h"
#include "coop/runmods.h"
#include "gen/mapgen.h"
#include "gos_env.h"
#include "gos_script.h"
#include <SDL3/SDL.h>
#include "mploadmap.h"
#include "uiskin.h"

#define MP_LOAD_MAP 101

// New LAN modes (M2 S2): everybody's drop under the player list, kept up
// to date by the NetLoadout messages (multplyr_coop.cpp).
void MPParameterScreen::renderTeamDrops(int playerCount)
{
    const int left = 30, right = 485, bottom = 410;
    int y = 86 + playerCount * 41 + 8;	// below the player rows
    if (y > bottom - 40)
        return;
    aFont& font = textObjects[11].font;
    const int line = (int)font.height() + 2;
    y = renderRunPanel(y, left, right);
    char text[512];
    cLoadString(IDS_COOP_TEAM_DROPS, text, sizeof(text) - 1);
    font.render(text, left, y, right - left, line, 0xffc66600, false, 0);
    y += line + 4;
    char format[256];
    cLoadString(IDS_COOP_DROP_SUMMARY, format, sizeof(format) - 1);
    long count = 0;
    const MC2Player* players = MPlayer->getPlayers(count);
    for (long i = 0; i < count && y + line <= bottom; ++i)
    {
        const NetLoadout* drop = MPlayer->getLoadout(players[i].commanderID);
        if (!drop)
            continue;
        snprintf(text, sizeof(text), format, players[i].name, (int)drop->numMechs, drop->dropWeight, drop->budgetLeft);
        font.render(text, left, y, right - left, line, players[i].ready ? 0xff00ff00 : 0xffffffff, false, 0);
        y += line;
        // the 'Mechs and their pilots, as many as fit on one line; each
        // name opens its loadout (renderLoadoutView)
        if (drop->numMechs && y + line <= bottom)
        {
            const long mx = userInput->getMouseX(), my = userInput->getMouseY();
            int x = left + 16;
            for (int m = 0; m < drop->numMechs; ++m)
            {
                char part[128];
                snprintf(part, sizeof(part), drop->mechs[m].pilotName[0] ? "%s (%s)%s" : "%s%.0s%s",
                    drop->mechs[m].variantName, drop->mechs[m].pilotName, m + 1 < drop->numMechs ? ", " : "");
                const int w = (int)font.width(part);
                if (x + w > right)
                    break;
                const int nameW = (int)font.width(drop->mechs[m].variantName);
                const GUI_RECT r = {x, y, x + nameW, y + line};
                const bool hover = mx >= r.left && mx < r.right && my >= r.top && my < r.bottom;
                font.render(part, x, y, w + 2, line, hover ? 0xffffffff : 0xff9a9a9a, false, 0);
                if (dropHitCount < (int)(sizeof(dropHits) / sizeof(dropHits[0])))
                {
                    dropHits[dropHitCount++] = DropHit{r, players[i].commanderID, m};
                    // test scripts click it by id (5000 + commander * 16 + mech)
                    gos_ScriptNoteButton(5000 + players[i].commanderID * 16 + m, (float)r.left, (float)r.top,
                        (float)r.right, (float)r.bottom);
                }
                x += w;
            }
            y += line;
        }
        y += 4;
    }
    if (dropHitCount && y + line <= bottom)
    {
        cLoadString(IDS_COOP_LOADOUT_VIEW_HINT, text, sizeof(text) - 1);
        font.render(text, left, y, right - left, line, 0xff6a6a6a, false, 0);
    }
}

// M2 S2: one 'Mech of a drop, read only: chassis, tonnage, cost and every
// component, over the player list.
void MPParameterScreen::renderLoadoutView()
{
    const NetLoadout* drop = viewCommander >= 0 ? MPlayer->getLoadout(viewCommander) : nullptr;
    if (!drop || viewMech < 0 || viewMech >= drop->numMechs)
    {
        viewCommander = -1;
        return;
    }
    const NetLoadoutMech& mech = drop->mechs[viewMech];
    aFont& font = textObjects[11].font;
    const int line = (int)font.height() + 2;
    // the same component once, with how many there are
    int ids[NET_LOADOUT_MAX_COMPONENTS], counts[NET_LOADOUT_MAX_COMPONENTS], kinds = 0;
    for (int c = 0; c < mech.numComponents && c < NET_LOADOUT_MAX_COMPONENTS; ++c)
    {
        int k = 0;
        while (k < kinds && ids[k] != mech.components[c])
            ++k;
        if (k == kinds)
        {
            ids[kinds] = mech.components[c];
            counts[kinds++] = 0;
        }
        ++counts[k];
    }
    const int rows = (kinds + 1) / 2;
    const GUI_RECT box = {30, 96, 485, std::min(410, 96 + 12 + line * (rows + 4) + 12)};
    uiskin::Draw(uiskin::LOADOUT, box);
    const char* owner = "";
    long count = 0;
    const MC2Player* players = MPlayer->getPlayers(count);
    for (long i = 0; i < count; ++i)
        if (players[i].commanderID == viewCommander)
            owner = players[i].name;
    char format[256], text[512], chassis[128] = "";
    cLoadString(IDS_COOP_LOADOUT_VIEW_TITLE, format, sizeof(format) - 1);
    snprintf(text, sizeof(text), format, owner, mech.variantName);
    const int left = box.left + 10, width = box.right - box.left - 20;
    int y = box.top + 8;
    font.render(text, left, y, width, line, 0xffc66600, false, 0);
    y += line;
    if (mech.chassisNameID)
        cLoadString(mech.chassisNameID, chassis, sizeof(chassis) - 1);
    cLoadString(IDS_COOP_LOADOUT_VIEW_INFO, format, sizeof(format) - 1);
    snprintf(text, sizeof(text), format, chassis, (int)mech.tonnage, mech.cost);
    font.render(text, left, y, width, line, uiskin::TextColor(uiskin::LOADOUT), false, 0);
    y += line + 4;
    // the components in two columns
    cLoadString(IDS_COOP_LOADOUT_VIEW_COUNT, format, sizeof(format) - 1);
    for (int c = 0; c < kinds && y + line * ((c % 2) ? 0 : 1) <= box.bottom - line - 8; ++c)
    {
        const LogisticsComponent* comp = LogisticsData::instance ? LogisticsData::instance->getComponent(ids[c]) : nullptr;
        const char* name = comp ? comp->getName() : "?";
        if (counts[c] > 1)
            snprintf(text, sizeof(text), format, name, counts[c]);
        else
            snprintf(text, sizeof(text), "%s", name);
        const int col = c % 2;
        font.render(text, left + col * (width / 2), y, width / 2 - 4, line, 0xff9a9a9a, false, 0);
        if (col == 1 || c + 1 == kinds)
            y += line;
    }
    cLoadString(IDS_COOP_LOADOUT_VIEW_CLOSE, text, sizeof(text) - 1);
    font.render(text, left, box.bottom - line - 6, width, line, 0xff6a6a6a, false, 0);
}

bool MPParameterScreen::updateLoadoutView()
{
    if (!coop::NewModeRoom())
    {
        viewCommander = -1;
        return false;
    }
    const bool click = userInput->isLeftClick();
    if (viewCommander >= 0)
    {
        if (click || gos_GetKeyStatus(KEY_ESCAPE) == KEY_RELEASED)
        {
            viewCommander = -1;
            soundSystem->playDigitalSample(LOG_SELECT);
        }
        return true;	// nothing under the view gets the input
    }
    if (!click)
        return false;
    const long x = userInput->getMouseX(), y = userInput->getMouseY();
    for (int i = 0; i < dropHitCount; ++i)
    {
        const GUI_RECT& r = dropHits[i].rect;
        if (x < r.left || x >= r.right || y < r.top || y >= r.bottom)
            continue;
        viewCommander = dropHits[i].commander;
        viewMech = dropHits[i].mech;
        soundSystem->playDigitalSample(LOG_SELECT);
        const NetLoadout* drop = MPlayer->getLoadout(viewCommander);
        fprintf(stderr, "[room] loadout view: commander %ld mech %d (%s, %d components)\n", viewCommander, viewMech,
            drop ? drop->mechs[viewMech].variantName : "?", drop ? (int)drop->mechs[viewMech].numComponents : 0);
        return true;
    }
    return false;
}

// F13: the room's game mode is the heading its map has in the map list.
long MPParameterScreen::currentModeKey()
{
    const char* map = MPlayer->missionSettings.map;
    if (!map[0])
        return 0;
    if (strcmp(modeKeyMap, map) != 0)
    {
        snprintf(modeKeyMap, sizeof(modeKeyMap), "%.63s", map);
        modeKeyCached = MPLoadMap::mapModeKey(map);
    }
    if (modeKeyCached)
        return modeKeyCached;
    // a client without the map: what the host told us
    if (MPlayer->missionSettings.gameMode != coop::MODE_CLASSIC)
        return coop::ModeHeading(MPlayer->missionSettings.gameMode, 0);
    const long type = MPlayer->missionSettings.missionType;
    return (type >= 0 && type < kMissionTypeNames) ? IDS_MP_LM_TYPE0 + type : 0;
}

GUI_RECT MPParameterScreen::modeBoxRect()
{
    if (modeCount < 0)
    {
        modeCount = MPLoadMap::listModes(modeKeys, modeMaps, 16);
        char text[128];
        for (long i = 0; i < modeCount; i++)
        {
            cLoadString(modeKeys[i], text, sizeof(text) - 1);
            modeBoxWidth = std::max(modeBoxWidth, (long)hoverLabelFont.width(text) + 8);
        }
    }
    // the box as wide as the mode's name, so the map name keeps its room
    char text[128];
    cLoadString(currentModeKey(), text, sizeof(text) - 1);
    const long width = std::min((long)hoverLabelFont.width(text) + 8 + 14, 170L);
    long right = textObjects[1].globalRight();
    if (aButton* loadMap = getButton(MP_LOAD_MAP))
        right = loadMap->globalRight();
    const long height = hoverLabelFont.height() + 6;
    const long top = textObjects[1].globalTop() - 2;
    return GUI_RECT{right - width, top, right, top + height};
}

// The open list, under the box and right-aligned with it.
GUI_RECT MPParameterScreen::modeListRect(const GUI_RECT& box)
{
    const long width = std::max(modeBoxWidth, box.right - box.left);
    return GUI_RECT{box.right - width, box.bottom, box.right, box.bottom + modeCount * (box.bottom - box.top)};
}

void MPParameterScreen::renderModeSelector()
{
    const long key = currentModeKey();
    if (!key)
        return;
    const GUI_RECT box = modeBoxRect();
    const long x = userInput->getMouseX(), y = userInput->getMouseY();
    const bool host = MPlayer->isHost() && !MPlayer->missionSettings.inProgress;
    const bool hovered = host && x >= box.left && x < box.right && y >= box.top && y < box.bottom;
    const uiskin::Element look = uiskin::State(uiskin::DROPDOWN, uiskin::DROPDOWN_HOVER, uiskin::DROPDOWN_DISABLED, host,
                                               hovered || modeListOpen);
    uiskin::Draw(look, box);
    char text[128];
    cLoadString(key, text, sizeof(text) - 1);
    const long padding = 4, rowHeight = box.bottom - box.top;
    hoverLabelFont.render(text, box.left + padding, box.top + 3, box.right - box.left - padding - 14,
                          rowHeight - 3, uiskin::TextColor(look), false, 0);
    // the map name ends where the box starts (for the others too)
    textObjects[1].resize(std::max(0L, box.left - 4 - textObjects[1].globalLeft()), (long)textObjects[1].height());
    if (!host)
        return;
    // a small down arrow
    const long ax = box.right - 9, ay = box.top + rowHeight / 2 - 2;
    if (!uiskin::DrawPicture(uiskin::ICON_ARROW_DOWN, GUI_RECT{ax - 4, ay, ax + 4, ay + 4}))
        for (long i = 0; i < 4; i++)
            drawRect(GUI_RECT{ax - 4 + i, ay + i, ax + 4 - i, ay + i + 1},
                     hovered || modeListOpen ? 0xffffb14a : 0xffff941e);
    if (!modeListOpen)
        return;
    const GUI_RECT list = modeListRect(box);
    uiskin::Draw(uiskin::DROPDOWN_LIST, list);
    for (long i = 0; i < modeCount; i++)
    {
        const GUI_RECT row = {list.left, list.top + i * rowHeight, list.right, list.top + (i + 1) * rowHeight};
        const bool over = x >= row.left && x < row.right && y >= row.top && y < row.bottom;
        // inside the list's border
        if (over)
            uiskin::Draw(uiskin::DROPDOWN_ROW_HOVER, GUI_RECT{row.left, row.top + (i == 0), row.right - 1, row.bottom});
        cLoadString(modeKeys[i], text, sizeof(text) - 1);
        hoverLabelFont.render(text, row.left + padding, row.top + 3, row.right - row.left - padding,
                              rowHeight - 3, modeKeys[i] == key ? 0xffffd040 : uiskin::TextColor(uiskin::DROPDOWN_LIST), false, 0);
    }
}

bool MPParameterScreen::updateModeSelector()
{
    if (modeSwallowRelease)
    {
        // a button under the list would take the release as its click (a
        // dialog that opened meanwhile may have had the release)
        const bool held = userInput->getMouseLeftButtonState() != MC2_MOUSE_UP;
        if (userInput->leftMouseReleased() || !held)
            modeSwallowRelease = false;
        if (held || userInput->leftMouseReleased())
            return true;
    }
    const bool host = MPlayer->isHost() && !MPlayer->missionSettings.inProgress;
    const long key = currentModeKey();
    if (!host || !key)
    {
        modeListOpen = false;
        return false;
    }
    const GUI_RECT box = modeBoxRect();
    const long x = userInput->getMouseX(), y = userInput->getMouseY();
    if (!userInput->isLeftClick())
        return modeListOpen;
    if (!modeListOpen)
    {
        if (x < box.left || x >= box.right || y < box.top || y >= box.bottom)
            return false;
        modeListOpen = true;
        modeSwallowRelease = true;
        soundSystem->playDigitalSample(LOG_SELECT);
        return true;
    }
    modeListOpen = false;
    modeSwallowRelease = true;
    const GUI_RECT list = modeListRect(box);
    if (x >= list.left && x < list.right && y >= list.top && y < list.bottom)
    {
        const long row = (y - list.top) / (box.bottom - box.top);
        if (row < modeCount && modeKeys[row] != key)
        {
            soundSystem->playDigitalSample(LOG_SELECT);
            // the mode's first map; LOAD MAP then lists the mode's maps
            fprintf(stderr, "[room] mode %ld map %s\n", modeKeys[row], modeMaps[row]);
            LogisticsData::instance->setCurrentMission(modeMaps[row]);
            setMission(modeMaps[row]);
            resetCheckBoxes();
        }
    }
    return true;
}

// M6: where the roguelike run stands, above the drops.
static const coop::RunState* RoomRun()
{
    const int mode = MPlayer->missionSettings.gameMode;
    if (!coop::IsRogueMode(mode))
        return nullptr;
    if (MPlayer->isHost())
        return &coop::HostRun(mode);
    return coop::RunView(mode);
}

static void PairText(char* out, size_t size, int curse, int blessing)
{
    char c[128], b[128], format[64];
    cLoadString(IDS_RUN_CURSE_0 + curse, c, sizeof(c) - 1);
    cLoadString(IDS_RUN_BLESS_0 + blessing, b, sizeof(b) - 1);
    cLoadString(IDS_RUN_PAIR, format, sizeof(format) - 1);
    snprintf(out, size, format, c, b);
}

int MPParameterScreen::renderRunPanel(int y, int left, int right)
{
    for (GUI_RECT& r : runOfferRect)
        r = GUI_RECT{0, 0, 0, 0};
    const coop::RunState* run = RoomRun();
    if (!run)
        return y;
    aFont& font = textObjects[11].font;
    const int line = (int)font.height() + 2;
    const coop::RunRules& rules = coop::Rules();
    char text[512], format[256];
    cLoadString(IDS_RUN_LEVEL, format, sizeof(format) - 1);
    int n = snprintf(text, sizeof(text), format, run->level, rules.levels);
    if (rules.bossEvery > 0 && run->level % rules.bossEvery == 0 && n > 0 && n < (int)sizeof(text))
        cLoadString(IDS_RUN_BOSS, text + n, (int)sizeof(text) - n - 1);
    font.render(text, left, y, right - left, line, 0xffffd040, false, 0);
    y += line;
    if (run->lastLevel > 0)
    {
        cLoadString(run->won ? IDS_RUN_LAST_WON : IDS_RUN_LAST_LOST, format, sizeof(format) - 1);
        snprintf(text, sizeof(text), format, run->lastLevel);
        font.render(text, left, y, right - left, line, 0xff9a9a9a, false, 0);
        y += line;
    }
    if (run->numCurses > 0)
    {
        EString curses;
        cLoadString(IDS_RUN_CURSES, text, sizeof(text) - 1);
        curses = text;
        for (int i = 0; i < run->numCurses; i++)
        {
            PairText(text, sizeof(text), run->curses[i], run->blessings[i]);
            curses += i ? "; " : " ";
            curses += text;
        }
        font.render(curses, left, y, right - left, line, 0xffff6040, false, 0);
        y += line;
    }
    // R4: the synergies of my own drop as it stands
    if (const NetLoadout* drop = MPlayer->getLoadout(MPlayer->commanderID))
    {
        int counts[coop::TAG_COUNT] = {};
        for (int m = 0; m < drop->numMechs; ++m)
        {
            const unsigned tags = coop::RunSynergyTags(
                gos_GetEnglishResourceString(gosResourceHandle, drop->mechs[m].chassisNameID));
            for (int t = 0; t < coop::TAG_COUNT; t++)
                counts[t] += (tags >> t) & 1;
        }
        EString syn;
        for (int t = 0; t < coop::TAG_COUNT; t++)
        {
            const int step = coop::SynergyStep(counts[t]);
            if (!step)
                continue;
            cLoadString(IDS_SYN_TAG_0 + t, text, sizeof(text) - 1);
            char part[160];
            snprintf(part, sizeof(part), "%s%s %d/4", syn.Length() ? ", " : " ", text, counts[t] > 4 ? 4 : counts[t]);
            syn += part;
        }
        if (syn.Length())
        {
            cLoadString(IDS_RUN_SYNERGY, text, sizeof(text) - 1);
            EString all = text;
            all += syn;
            font.render(all, left, y, right - left, line, 0xff60d0ff, false, 0);
            y += line;
        }
    }
    y = renderModPanel(y, left, right, *run);
    if (run->choosing)
    {
        const bool host = MPlayer->isHost();
        cLoadString(host ? IDS_RUN_CHOOSE : IDS_RUN_WAIT_CHOICE, text, sizeof(text) - 1);
        font.render(text, left, y, right - left, line, 0xffffffff, false, 0);
        y += line + 2;
        if (host)
        {
            const long mx = userInput->getMouseX(), my = userInput->getMouseY();
            for (int i = 0; i < 3; i++)
            {
                const GUI_RECT r = {left + 16, y, right, y + line + 2};
                runOfferRect[i] = r;
                const bool over = mx >= r.left && mx < r.right && my >= r.top && my < r.bottom;
                uiskin::Draw(over ? uiskin::SHOP_ITEM_HOVER : uiskin::SHOP_ITEM, r);
                drawEmptyRect(r, 0xffff941e, 0xffff941e);
                PairText(text, sizeof(text), run->offerCurse[i], run->offerBless[i]);
                font.render(text, r.left + 4, r.top + 2, r.right - r.left - 8, line, 0xffff941e, false, 0);
                y += line + 5;
            }
        }
    }
    return y + 6;
}

// R5: my run player (the host's numbers) and what I may spend on mods
static const coop::RunPlayer* MyRunPlayer(const coop::RunState& run)
{
    char name[32];
    MPlayer->runPlayerName(MPlayer->commanderID, name, sizeof(name));
    for (int i = 0; i < run.numPlayers; i++)
        if (strcmp(run.players[i].name, name) == 0)
            return &run.players[i];
    return nullptr;
}

static void ModText(char* out, size_t size, const coop::RunMod& m, int index)
{
    char name[128], stat[64];
    cLoadString(coop::RunModNameString(index), name, sizeof(name) - 1);
    int n = snprintf(out, size, "%s:", name);
    auto add = [&](int id, int a, int b) {
        char format[128];
        cLoadString(id, format, sizeof(format) - 1);
        if (n > 0 && n < (int)size)
            n += snprintf(out + n, size - n, " ");
        if (n > 0 && n < (int)size)
            n += snprintf(out + n, size - n, format, a, b);
    };
    for (int s = 0; s < coop::STAT_COUNT && n > 0 && n < (int)size; s++)
    {
        const float v = m.effect.value[s];
        if (v == 1.0f)
            continue;
        cLoadString(IDS_RUN_STAT_0 + s, stat, sizeof(stat) - 1);
        const int pct = (int)((v - 1.0f) * 100.0f + (v >= 1.0f ? 0.5f : -0.5f));
        n += snprintf(out + n, size - n, " %s %+d%%", stat, pct);
    }
    // R5: what that class's hits do, and which class it is for
    const coop::HitEffects& h = m.hit;
    if (h.splash > 0.0f)
        add(IDS_RUN_HIT_SPLASH, (int)(h.splash * 100.0f + 0.5f), 0);
    if (h.mark > 0.0f)
        add(IDS_RUN_HIT_MARK, (int)(h.mark * 100.0f + 0.5f), (int)h.markSeconds);
    if (h.burn > 0.0f)
        add(IDS_RUN_HIT_BURN, (int)h.burnSeconds, 0);
    if (h.ion > 0.0f)
        add(IDS_RUN_HIT_ION, (int)h.ion, 0);
    if (h.selfJam > 0.0f)
        add(IDS_RUN_HIT_SELFJAM, (int)(h.selfJam * 100.0f + 0.5f), 0);
    if (m.weaponClass >= 0 && n > 0 && n < (int)size)
    {
        char cls[64], format[64];
        cLoadString(IDS_WEAPON_CLASS_0 + m.weaponClass, cls, sizeof(cls) - 1);
        cLoadString(IDS_RUN_MOD_CLASS, format, sizeof(format) - 1);
        n += snprintf(out + n, size - n, " ");
        if (n > 0 && n < (int)size)
            snprintf(out + n, size - n, format, cls);
    }
}

int MPParameterScreen::renderModPanel(int y, int left, int right, const coop::RunState& run)
{
    for (GUI_RECT& r : modOfferRect)
        r = GUI_RECT{0, 0, 0, 0};
    for (GUI_RECT& r : modMechRect)
        r = GUI_RECT{0, 0, 0, 0};
    rerollRect = GUI_RECT{0, 0, 0, 0};
    const coop::RunPlayer* me = MyRunPlayer(run);
    if (!me || run.over || MPlayer->missionSettings.inProgress || coop::RunModCount() == 0)
        return y;
    aFont& font = textObjects[11].font;
    const int line = (int)font.height() + 2;
    const long mx = userInput->getMouseX(), my = userInput->getMouseY();
    auto over = [&](const GUI_RECT& r) { return mx >= r.left && mx < r.right && my >= r.top && my < r.bottom; };
    const auto* info = MPlayer->getPlayerInfo(MPlayer->commanderID);
    const NetLoadout* drop = MPlayer->getLoadout(MPlayer->commanderID);
    int spare = info ? (int)info->cBills : 0;
    if (drop && drop->numMechs > 0)
        spare = drop->budgetLeft;
    char text[512], format[256];
    // R3: my own shop: its 'Mechs and a button for a new one
    const int myIndex = (int)(me - run.players);
    {
        gen::MapSpec spec;
        std::string mechs;
        if (gen::ParseMapName(MPlayer->missionSettings.map, spec))
            for (const std::string& m : gen::ShopMechs(spec, coop::RunShopSalt(myIndex, me->rerolls)))
            {
                // the name the purchase screen shows (the file name when unknown)
                char shown[64];
                const long id = LogisticsData::instance ? LogisticsData::instance->chassisNameOfFile(m.c_str()) : 0;
                if (id)
                    cLoadString(id, shown, sizeof(shown) - 1);
                else
                    snprintf(shown, sizeof(shown), "%s", m.c_str());
                mechs += (mechs.empty() ? "" : ", ") + std::string(shown);
            }
        cLoadString(IDS_RUN_SHOP_MECHS, format, sizeof(format) - 1);
        snprintf(text, sizeof(text), format, mechs.c_str());
        const int h = std::max((int)font.height(text, right - left), line);
        font.render(text, left, y, right - left, h, 0xffc0ff80, false, 0);
        y += h + 2;
        const bool canReroll = me->rerolls < coop::Rules().rerollMax;
        if (canReroll)
        {
            cLoadString(IDS_RUN_REROLL, format, sizeof(format) - 1);
            snprintf(text, sizeof(text), format, coop::RunRerollCost(coop::Rules(), me->rerolls));
        }
        else
            cLoadString(IDS_RUN_REROLL_NONE, text, sizeof(text) - 1);
        const GUI_RECT r = {left + 16, y, std::min(right, left + 16 + (int)font.width(text) + 10), y + line + 2};
        rerollRect = canReroll ? r : GUI_RECT{0, 0, 0, 0};
        uiskin::Draw(uiskin::State(uiskin::SHOP_ITEM, uiskin::SHOP_ITEM_HOVER, uiskin::SHOP_ITEM_LOCKED, canReroll, over(r)), r);
        drawEmptyRect(r, 0xff808080, 0xff808080);
        font.render(text, r.left + 4, r.top + 2, r.right - r.left - 8, line,
                    uiskin::TextColor(canReroll ? uiskin::SHOP_ITEM : uiskin::SHOP_ITEM_LOCKED), false, 0);
        y += line + 6;
    }
    int offers[3];
    coop::RunPlayerModOffers(run, myIndex, offers);
    cLoadString(IDS_RUN_MOD_SHOP, format, sizeof(format) - 1);
    snprintf(text, sizeof(text), format, spare);
    font.render(text, left, y, right - left, line, 0xffc0ff80, false, 0);
    y += line + 2;
    for (int i = 0; i < 3; i++)
    {
        const int mod = offers[i];
        const coop::RunMod* m = coop::RunModAt(mod);
        if (!m)
            continue;
        const bool unlocked = (me->unlocked >> mod) & 1;
        char what[400], cost[64];
        ModText(what, sizeof(what), *m, mod);
        if (unlocked)
            cLoadString(IDS_RUN_MOD_UNLOCKED, cost, sizeof(cost) - 1);
        else
        {
            cLoadString(IDS_RUN_MOD_UNLOCK, format, sizeof(format) - 1);
            snprintf(cost, sizeof(cost), format, m->unlockCost);
        }
        char tier[64];
        cLoadString(IDS_RUN_MOD_TIER0 + m->tier, tier, sizeof(tier) - 1);
        snprintf(text, sizeof(text), "%s %s (%s)", tier, what, cost);
        const int h = std::max((int)font.height(text, right - left - 16 - 8), line);
        const GUI_RECT r = {left + 16, y, right, y + h + 2};
        modOfferRect[i] = r;
        const unsigned tierColor[3] = {0xff60ff60, 0xffffe040, 0xffff5040};
        // the frame always shows the tier
        const uiskin::Element shown = unlocked ? uiskin::SHOP_ITEM : uiskin::SHOP_ITEM_LOCKED;
        uiskin::Draw(modChosen == mod ? uiskin::SHOP_ITEM_CHOSEN : over(r) ? uiskin::SHOP_ITEM_HOVER : shown, r);
        drawEmptyRect(r, tierColor[m->tier], tierColor[m->tier]);
        font.render(text, r.left + 4, r.top + 2, r.right - r.left - 8, h, uiskin::TextColor(shown), false, 0);
        y += h + 5;
    }
    if (!drop || drop->numMechs <= 0)
        return y + 2;
    const coop::RunMod* chosen = coop::RunModAt(modChosen);
    cLoadString(IDS_RUN_MOD_FIT, format, sizeof(format) - 1);
    snprintf(text, sizeof(text), format, chosen ? chosen->installCost : 0);
    const int hint = std::max((int)font.height(text, right - left), line);
    font.render(text, left, y, right - left, hint, 0xff9a9a9a, false, 0);
    y += hint + 2;
    int x = left + 16;
    for (int s = 0; s < drop->numMechs && s < 12; s++)
    {
        char modName[128];
        const int fitted = me->installs[s] - 1;
        if (fitted >= 0)
            cLoadString(coop::RunModNameString(fitted), modName, sizeof(modName) - 1);
        else
            cLoadString(IDS_RUN_MOD_NONE, modName, sizeof(modName) - 1);
        snprintf(text, sizeof(text), "%s: %s", drop->mechs[s].variantName, modName);
        const int w = (int)font.width(text) + 10;
        if (x + w > right && x > left + 16)
        {
            x = left + 16;
            y += line + 5;
        }
        const GUI_RECT r = {x, y, x + w, y + line + 2};
        modMechRect[s] = r;
        uiskin::Draw(over(r) ? uiskin::SHOP_ITEM_HOVER : uiskin::SHOP_ITEM, r);
        drawEmptyRect(r, 0xff808080, 0xff808080);
        font.render(text, r.left + 4, r.top + 2, w - 8, line, fitted >= 0 ? 0xffc0ff80 : uiskin::TextColor(uiskin::SHOP_ITEM),
                    false, 0);
        x += w + 6;
    }
    return y + line + 8;
}

bool MPParameterScreen::updateModPanel()
{
    const int mode = MPlayer->missionSettings.gameMode;
    if (MPlayer->missionSettings.inProgress || !coop::IsRogueMode(mode))
        return false;
    const coop::RunState* run = coop::RunView(mode);
    const coop::RunPlayer* me = run ? MyRunPlayer(*run) : nullptr;
    if (!me)
        return false;
    const bool left = userInput->isLeftClick(), rightClick = userInput->isRightClick();
    if (!left && !rightClick)
        return false;
    const long x = userInput->getMouseX(), y = userInput->getMouseY();
    auto in = [&](const GUI_RECT& r) { return r.right > r.left && x >= r.left && x < r.right && y >= r.top && y < r.bottom; };
    if (left && in(rerollRect))
    {
        MPlayer->requestRunMod(RUN_MOD_REROLL, 0, 0);
        soundSystem->playDigitalSample(LOG_SELECT);
        return true;
    }
    int offers[3];
    coop::RunPlayerModOffers(*run, (int)(me - run->players), offers);
    for (int i = 0; i < 3 && left; i++)
    {
        if (!in(modOfferRect[i]))
            continue;
        const int mod = offers[i];
        if (mod < 0)
            continue;
        if ((me->unlocked >> mod) & 1)
            modChosen = modChosen == mod ? -1 : mod;
        else
            MPlayer->requestRunMod(RUN_MOD_UNLOCK, 0, mod);
        soundSystem->playDigitalSample(LOG_SELECT);
        return true;
    }
    for (int s = 0; s < 12; s++)
    {
        if (!in(modMechRect[s]))
            continue;
        if (rightClick)
            MPlayer->requestRunMod(RUN_MOD_INSTALL, s, -1);
        else if (modChosen >= 0)
            MPlayer->requestRunMod(RUN_MOD_INSTALL, s, modChosen);
        else
            return false;
        soundSystem->playDigitalSample(LOG_SELECT);
        return true;
    }
    return false;
}

bool MPParameterScreen::updateRunPanel()
{
    if (updateModPanel())
        return true;
    const int mode = MPlayer->missionSettings.gameMode;
    if (!MPlayer->isHost() || MPlayer->missionSettings.inProgress || !coop::IsRogueMode(mode) ||
        !coop::HostRun(mode).choosing)
        return false;
    int pick = -1;
    if (const char* env = gos_Env(GosEnv::RUN_PICK))	// bot tests
        if (env[0])
            pick = atoi(env);
    if (pick < 0 && userInput->isLeftClick())
    {
        const long x = userInput->getMouseX(), y = userInput->getMouseY();
        for (int i = 0; i < 3; i++)
        {
            const GUI_RECT& r = runOfferRect[i];
            if (r.right > r.left && x >= r.left && x < r.right && y >= r.top && y < r.bottom)
                pick = i;
        }
    }
    if (pick < 0 || !coop::RunHostPick(mode, pick))
        return false;
    // a curse may make the level harder: that is another map
    const char* level = coop::RunRoomMap(mode);
    if (strcmp(level, MPlayer->missionSettings.map) != 0)
    {
        snprintf(MPlayer->missionSettings.map, sizeof(MPlayer->missionSettings.map), "%s", level);
        setMission(MPlayer->missionSettings.map, true);
        printf("[run] room map %s\n", level);
        fflush(stdout);
    }
    soundSystem->playDigitalSample(LOG_SELECT);
    MPlayer->sendRunState(true);
    return true;
}
