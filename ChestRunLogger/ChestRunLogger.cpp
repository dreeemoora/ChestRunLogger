#include "ChestRunLogger.h"
#include "SpawnMapTemplate.h"

#include <shellapi.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string_view>
#include <system_error>

#include <GWCA/Constants/Constants.h>
#include <GWCA/Constants/ItemIDs.h>
#include <GWCA/Context/MapContext.h>
#include <GWCA/GameEntities/Agent.h>
#include <GWCA/GameEntities/Map.h>
#include <GWCA/GameEntities/Pathing.h>
#include <GWCA/GameEntities/Player.h>
#include <GWCA/Managers/AgentMgr.h>
#include <GWCA/Managers/ChatMgr.h>
#include <GWCA/Managers/ItemMgr.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/PartyMgr.h>
#include <GWCA/Managers/PlayerMgr.h>
#include <GWCA/Managers/StoCMgr.h>
#include <GWCA/Managers/UIMgr.h>
#include <GWCA/Packets/StoC.h>

#include <Timer.h>

namespace {
    constexpr uint32_t AGENT_STATE_DEAD = 16;
    constexpr uint32_t LOCKED_CHEST_EXTRA_TYPE = static_cast<uint32_t>(GW::Constants::ModelID::LockedChest);

    constexpr float CHEST_LOOT_RADIUS = 400.f;
    constexpr clock_t INTERACT_TTL_MS = 30000;
    // ItemUpdateOwner and the lockpick/key removal can land after the loot appears.
    constexpr clock_t FINALIZE_MIN_MS = 3000;
    constexpr clock_t FINALIZE_MAX_MS = 8000;
    constexpr clock_t CHEST_MESSAGE_MATCH_MS = 3000;
    constexpr clock_t CHEST_MESSAGE_TTL_MS = 5000;
    constexpr clock_t TERMINATE_DECODE_TIMEOUT_MS = 5000;
    constexpr clock_t CSV_RETRY_MS = 2000;
    constexpr clock_t INVENTORY_COUNT_MS = 250;
    constexpr clock_t SPAWN_SCAN_MS = 500;
    constexpr float MAX_STEP_DISTANCE = 1500.f;
    constexpr double MIN_RUN_SECONDS = 10.0;
    constexpr size_t MAX_RECENT_OPENINGS = 300;
    constexpr float LEAVE_PORTAL_RANGE = 1500.f;
    constexpr float ARRIVE_PORTAL_RANGE = 2500.f;
    constexpr int SAME_PORTAL_RANGE = 300;
    constexpr int SPAWN_ENTRANCE_RANGE = 1500;
    constexpr int EXITS_LOCK_ATTEMPTS = 5;
    constexpr DWORD EXITS_LOCK_WAIT_MS = 5;
    constexpr clock_t EXITS_RELOAD_MS = 2000;
    constexpr size_t EXIT_NAME_SIZE = 96;

    // Toolbox's own Favor Tracker already polls /favor every 30s; only poll ourselves when it is off.
    constexpr clock_t FAVOR_STALE_MS = 60000;
    constexpr clock_t FAVOR_REPLY_WINDOW_MS = 3000;

    constexpr uint32_t MOD_REQUIREMENT = 0x2798;
    constexpr uint32_t MOD_DAMAGE = 0xa7a8;
    constexpr uint32_t MOD_DAMAGE_TYPE = 0x24b8;
    constexpr uint32_t MOD_KIT = 0x25E8;
    constexpr uint32_t MOD_USES = 0x2458;
    constexpr uint32_t KIT_IDENTIFY = 1;

    constexpr uint32_t INTERACTION_IDENTIFIED = 0x1;
    constexpr uint32_t INTERACTION_GREEN = 0x10;
    constexpr uint32_t INTERACTION_GOLD = 0x20000;
    constexpr uint32_t INTERACTION_PURPLE = 0x400000;
    constexpr uint32_t INTERACTION_INSCRIBABLE = 0x08000000;
    constexpr wchar_t BLUE_NAME_TAG = 0xA3F;
    constexpr uint32_t NEVER_IDENTIFIED_MODEL_FILE = 0x44CAC;

    constexpr clock_t INVENTORY_WATCH_MS = 500;
    // The name and description strings are replaced a moment after the identified flag flips.
    constexpr clock_t IDENTIFIED_SETTLE_MS = 750;
    constexpr clock_t MODS_WRITE_MS = 2000;
    constexpr clock_t UNMATCHED_KEEP_MS = 30000;
    constexpr clock_t PICKUP_KEEP_MS = 180000;
    // The logging account sometimes never receives a party member's drop, so the opener adds that row itself.
    constexpr clock_t MISSED_ROW_WAIT_MS = 45000;
    constexpr int MISSED_ROW_WINDOW_S = 300;
    constexpr clock_t IDENTIFY_TIMEOUT_MS = 5000;
    constexpr clock_t IDENTIFY_PACE_MS = 250;

    constexpr GW::Constants::Bag INVENTORY_BAGS[] = {GW::Constants::Bag::Backpack, GW::Constants::Bag::Belt_Pouch,
        GW::Constants::Bag::Bag_1, GW::Constants::Bag::Bag_2};

    constexpr wchar_t MSG_CHEST_REVEALS = 0x7ED;
    constexpr wchar_t ARG_FIRST = 0x10A;
    constexpr wchar_t ARG_PLAYER_NUMBER = 0x10F;
    constexpr wchar_t ARG_LITERAL = 0x107;
    constexpr wchar_t ARG_END = 0x1;
    constexpr wchar_t PLAYER_NAME_TOKEN = 0xBA9;

    struct SkinName {
        std::string_view item;
        std::string_view model_file_id;
        std::string_view skin;
    };
    constexpr std::string_view PLAIN_NAME = "-";
    constexpr SkinName WIKI_SKIN_NAMES[] = {
        {"Accursed Icon", "41031", "diamond"},
        {"Accursed Icon", "284903", "diamond"},
        {"Accursed Icon", "136157", "gorgon"},
        {"Accursed Icon", "284939", "gorgon"},
        {"Air Staff", "123442", "lightning spire"},
        {"Air Staff", "136073", "lightning spire"},
        {"Air Staff", "176741", "metal"},
        {"Air Staff", "175812", "normal"},
        {"Ancient Daggers", "230787", "common"},
        {"Ancient Daggers", "230790", "rare"},
        {"Ancient Daggers", "230793", "uncommon"},
        {"Ancient Scythe", "231046", "common"},
        {"Ancient Scythe", "231047", "rare"},
        {"Ancient Scythe", "231048", "uncommon"},
        {"Battle Axe", "63421", "cleaver"},
        {"Battle Axe", "164782", "cleaver"},
        {"Battle Axe", "9488", "great"},
        {"Battle Axe", "164781", "great"},
        {"Battle Axe", "9364", "hatchet"},
        {"Battle Axe", "9483", "hatchet"},
        {"Battle Axe", "284899", "hatchet"},
        {"Battle Axe", "284930", "hatchet"},
        {"Battle Axe", "9494", "pick"},
        {"Battle Axe", "164925", "pick"},
        {"Bone Idol", "176438", "hooked"},
        {"Bone Idol", "81180", "horned skull"},
        {"Bone Idol", "135980", "horned skull"},
        {"Cane", "93541", "Domination"},
        {"Cane", "230417", "Domination"},
        {"Cane", "93544", "Illusion"},
        {"Cane", "136048", "Illusion"},
        {"Channeling Rod", "176648", "forked"},
        {"Channeling Rod", "176643", "loop"},
        {"Charr Axe", "337639", "Bonus Mission Pack"},
        {"Charr Axe", "40445", "Eye of the North"},
        {"Charr Axe", "164926", "Eye of the North"},
        {"Cleaver", "175832", "Canthan"},
        {"Cleaver", "63421", "Tyrian"},
        {"Cleaver", "164782", "Tyrian"},
        {"Communing Staff", "175623", "conjuring"},
        {"Communing Staff", "175618", "eerie"},
        {"Crude Axe", "175799", "Canthan"},
        {"Crude Axe", "230711", "Elonian"},
        {"Deadly Cesta", "94937", "-"},
        {"Deadly Cesta", "284928", "-"},
        {"Deadly Cesta", "94936", "truncheon"},
        {"Deadly Cesta", "284910", "truncheon"},
        {"Divine Symbol", "136164", "chalice"},
        {"Divine Symbol", "284959", "chalice"},
        {"Divine Symbol", "92509", "loop"},
        {"Divine Symbol", "135987", "loop"},
        {"Earth Staff", "175817", "core"},
        {"Earth Staff", "87301", "crystallized"},
        {"Earth Staff", "136074", "crystallized"},
        {"Earth Staff", "231315", "granite"},
        {"Earth Staff", "285017", "granite"},
        {"Earth Staff", "176736", "metal"},
        {"Earth Staff", "136218", "obsidian"},
        {"Eerie Focus", "176454", "ornamented"},
        {"Eerie Focus", "230842", "ouroboros"},
        {"Elonian Daggers", "230757", "common"},
        {"Elonian Daggers", "230758", "rare"},
        {"Elonian Daggers", "230761", "uncommon"},
        {"Fire Staff", "175822", "core"},
        {"Fire Staff", "284924", "core"},
        {"Fire Staff", "40745", "inscribed"},
        {"Fire Staff", "136069", "inscribed"},
        {"Fire Staff", "176721", "metal"},
        {"Flame Artifact", "136161", "eye"},
        {"Flame Artifact", "89531", "flame"},
        {"Flame Artifact", "284906", "flame"},
        {"Flatbow", "97352", "feathered"},
        {"Flatbow", "164789", "feathered"},
        {"Flatbow", "9380", "wooden"},
        {"Flatbow", "284900", "wooden"},
        {"Gladius", "230641", "gladius"},
        {"Gladius", "9454", "short sword"},
        {"Gladius", "284927", "short sword"},
        {"Grim Cesta", "123395", "claw"},
        {"Grim Cesta", "136158", "claw"},
        {"Grim Cesta", "41031", "diamond"},
        {"Grim Cesta", "284903", "diamond"},
        {"Grim Cesta", "87357", "gauntlet"},
        {"Grim Cesta", "135979", "gauntlet"},
        {"Grim Cesta", "136157", "gorgon"},
        {"Grim Cesta", "284939", "gorgon"},
        {"Grim Cesta", "123391", "knife"},
        {"Grim Cesta", "136154", "knife"},
        {"Hand Axe", "176318", "Canthan"},
        {"Hand Axe", "285110", "Canthan"},
        {"Hand Axe", "63418", "Tyrian"},
        {"Hand Axe", "164786", "Tyrian"},
        {"Hornbow", "63222", "Mursaat"},
        {"Hornbow", "164929", "Mursaat"},
        {"Hornbow", "9510", "dragon"},
        {"Hornbow", "164776", "dragon"},
        {"Hornbow", "97346", "stoneshard"},
        {"Hornbow", "164792", "stoneshard"},
        {"Idol", "136157", "gorgon"},
        {"Idol", "284939", "gorgon"},
        {"Idol", "87278", "hand"},
        {"Idol", "135978", "hand"},
        {"Idol", "123391", "knife"},
        {"Idol", "136154", "knife"},
        {"Inscribed Chakram", "41031", "diamond"},
        {"Inscribed Chakram", "284903", "diamond"},
        {"Inscribed Chakram", "89522", "metal"},
        {"Inscribed Chakram", "230414", "metal"},
        {"Inscribed Chakram", "98845", "wooden"},
        {"Inscribed Chakram", "136150", "wooden"},
        {"Jeweled Chakram", "41031", "diamond"},
        {"Jeweled Chakram", "284903", "diamond"},
        {"Jeweled Chakram", "89525", "metal"},
        {"Jeweled Chakram", "230415", "metal"},
        {"Jeweled Chakram", "98848", "stone"},
        {"Jeweled Chakram", "136151", "stone"},
        {"Jeweled Chalice", "89528", "-"},
        {"Jeweled Chalice", "284902", "-"},
        {"Jeweled Chalice", "98851", "aureate chalice"},
        {"Jeweled Chalice", "136152", "aureate chalice"},
        {"Jeweled Staff", "87300", "metal"},
        {"Jeweled Staff", "136070", "metal"},
        {"Jeweled Staff", "136215", "twin serpent"},
        {"Jeweled Staff", "284953", "twin serpent"},
        {"Long Sword", "14401", "-"},
        {"Long Sword", "164817", "-"},
        {"Long Sword", "39791", "Ascalon Razor"},
        {"Long Sword", "164810", "Ascalon Razor"},
        {"Long Sword", "9454", "Short Sword"},
        {"Long Sword", "284927", "Short Sword"},
        {"Long Sword", "14398", "crystalline"},
        {"Long Sword", "284956", "crystalline"},
        {"Longbow", "9507", "Across the Wall"},
        {"Longbow", "284901", "Across the Wall"},
        {"Longbow", "98835", "The Hunter's Horn"},
        {"Longbow", "164790", "The Hunter's Horn"},
        {"Longbow", "97352", "feathered"},
        {"Longbow", "164789", "feathered"},
        {"Longbow", "9380", "wooden"},
        {"Longbow", "284900", "wooden"},
        {"Restoration Staff", "175623", "conjuring"},
        {"Sickle", "175855", "crescent"},
        {"Sickle", "63424", "doubleaxe"},
        {"Sickle", "136130", "doubleaxe"},
        {"Spawning Wand", "176623", "claw"},
        {"Spawning Wand", "176638", "wrapped"},
        {"Steel Daggers", "230766", "common"},
        {"Steel Daggers", "230769", "rare"},
        {"Steel Daggers", "230772", "uncommon"},
        {"Tall Shield", "9426", "-"},
        {"Tall Shield", "14372", "-"},
        {"Tall Shield", "284919", "-"},
        {"Tall Shield", "284944", "-"},
        {"Tall Shield", "40735", "Bandit Raid"},
        {"Tall Shield", "136205", "Bandit Raid"},
        {"Tall Shield", "9528", "Buckler"},
        {"Tall Shield", "13547", "Buckler"},
        {"Tall Shield", "284949", "Buckler"},
        {"Tall Shield", "285098", "Buckler"},
        {"Talon Daggers", "230803", "common"},
        {"Talon Daggers", "230808", "rare"},
        {"The Stonebreaker", "39760", "axe"},
        {"The Stonebreaker", "164927", "axe"},
        {"The Stonebreaker", "176059", "hammer"},
        {"The Stonebreaker", "284977", "hammer"},
        {"The Stonebreaker", "176618", "wand"},
        {"Tribal Shield", "231225", "crude"},
        {"Tribal Shield", "231169", "effigy"},
        {"War Hammer", "123410", "Krytan"},
        {"War Hammer", "164801", "Krytan"},
        {"War Hammer", "39765", "Trouble in the Woods"},
        {"War Hammer", "164800", "Trouble in the Woods"},
        {"War Hammer", "39770", "ball"},
        {"War Hammer", "284942", "ball"},
        {"War Hammer", "39776", "dwarven"},
        {"War Hammer", "284940", "dwarven"},
        {"War Hammer", "39779", "lion"},
        {"War Hammer", "284907", "lion"},
        {"War Hammer", "9513", "ram"},
        {"War Hammer", "164807", "ram"},
        {"War Hammer", "123420", "spiked"},
        {"War Hammer", "164823", "spiked"},
        {"Water Staff", "175827", "core"},
        {"Water Staff", "40745", "inscribed"},
        {"Water Staff", "136069", "inscribed"},
        {"Water Staff", "176731", "metal"},
    };
    // Absent from every Gw.dat checked; every other wiki skin of these names is in the table above.
    constexpr std::pair<std::string_view, std::string_view> ONLY_UNLISTED_SKIN[] = {
        {"Restoration Staff", "curved"},
        {"Talon Daggers", "uncommon"},
    };

    enum DecodeSlot : uintptr_t {
        DecodeLootName,
        DecodeLootInfo,
        DecodeChestName,
        DecodeMapName,
        DecodeChatChest,
        DecodeGuessName,
        DecodeIdentifiedName,
        DecodeIdentifiedInfo,
    };
    constexpr uintptr_t DECODE_SLOT_BITS = 4;

    // The leading "sep=" line makes Excel split columns on double-click whatever the reader's Windows locale.
    constexpr const char* CSV_HEADER =
        "date;time;run_id;map_id;map_name;mode;party_players;party_heroes;party_henchmen;favor;"
        "chest_number;chest_name;chest_agent_id;chest_x;chest_y;chest_z;opened_by;lockpicks_before;lockpicks_after;lockpick_broke;"
        "item_name;quantity;value;rarity;item_x;item_y;item_id;model_id;model_file_id;item_type;profession;req_value;req_attribute;"
        "damage_min;damage_max;damage_type;inscribable;dye;interaction;item_formula;raw_mods;"
        "identified_name;identified_mods;identified_raw_mods;picked_up";
    constexpr size_t OPENER_FIELDS = 4;
    constexpr size_t ITEM_FIELDS = 21;

    constexpr float GAME_UNITS_PER_WORLD_MAP_UNIT = 96.f;
    constexpr float MAX_TOWN_ICON_DISTANCE = 100.f;
    constexpr float MAX_OUTSIDE_AREA_DISTANCE = 80.f;
    constexpr float SAME_SCORE_MARGIN = 2.f;

    struct WorldRect {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    };

    WorldRect WorldMapBounds(const GW::AreaInfo& info)
    {
        const auto* b = info.icon_start_x ? &info.icon_start_x : &info.icon_start_x_dupe;
        return {static_cast<float>(b[0]), static_cast<float>(b[1]), static_cast<float>(b[2]), static_cast<float>(b[3])};
    }

    bool IsTown(const GW::AreaInfo& info)
    {
        using GW::RegionType;
        return info.type == RegionType::Outpost || info.type == RegionType::City || info.type == RegionType::MissionOutpost || info.type == RegionType::Marketplace;
    }

    bool CanLeadTo(const GW::AreaInfo& info)
    {
        constexpr uint32_t off_world_map_flag = 0x20, bogus_flags = 0x5000000, debug_flag = 0x80000000;
        if (info.flags & off_world_map_flag || (info.flags & bogus_flags) == bogus_flags || info.flags & debug_flag) {
            return false;
        }
        return IsTown(info) || info.type == GW::RegionType::ExplorableZone;
    }

    struct AreaScore {
        bool inside = false;
        float distance = FLT_MAX;
    };

    // A box holding the portal beats any box beside it; among each kind the nearest edge wins.
    AreaScore ScoreArea(const GW::AreaInfo& info, const float x, const float y)
    {
        const auto r = WorldMapBounds(info);
        if (r.x1 - r.x0 < 1.f || r.y1 - r.y0 < 1.f) {
            return {};
        }
        const auto outside = std::hypot(std::max({r.x0 - x, 0.f, x - r.x1}), std::max({r.y0 - y, 0.f, y - r.y1}));
        if (outside > MAX_OUTSIDE_AREA_DISTANCE) {
            return {};
        }
        if (outside > 0.f) {
            return {false, outside};
        }
        return {true, std::min({x - r.x0, r.x1 - x, y - r.y0, r.y1 - y})};
    }

    constexpr const char* RARITY_ORDER[] = {"White", "Blue", "Purple", "Gold", "Green"};

    ChestRunLogger* g_instance = nullptr;
    GW::HookEntry OnAgentState_Entry;
    GW::HookEntry OnAgentAdd_Entry;
    GW::HookEntry OnItemUpdateOwner_Entry;
    GW::HookEntry OnItemReuseId_Entry;
    GW::HookEntry OnMapLoad_Entry;
    GW::HookEntry OnChat_Entry;
    GW::HookEntry OnWorldAction_Entry;

    void OnAgentState(GW::HookStatus*, GW::Packet::StoC::AgentState* packet)
    {
        if (g_instance && packet) {
            g_instance->OnAgentStateChanged(packet->agent_id, (packet->state & AGENT_STATE_DEAD) != 0);
        }
    }

    void OnAgentAdd(GW::HookStatus*, GW::Packet::StoC::AgentAdd* packet)
    {
        if (g_instance && packet && packet->type == 4 && packet->flags == 0) {
            g_instance->OnItemDropped(packet->agent_type, packet->position);
            g_instance->TrackGroundDrop(packet->agent_type, packet->position);
        }
    }

    void OnItemUpdateOwner(GW::HookStatus*, GW::Packet::StoC::ItemUpdateOwner* packet)
    {
        if (g_instance && packet) {
            g_instance->OnItemOwnerChanged(packet->item_id, packet->owner_agent_id);
        }
    }

    void OnItemReuseId(GW::HookStatus*, GW::Packet::StoC::ItemGeneral_ReuseID* packet)
    {
        if (g_instance && packet) {
            g_instance->OnItemIdReused(packet->item_id);
        }
    }

    void OnMapLoad(GW::HookStatus*, GW::Packet::StoC::MapLoaded*)
    {
        if (g_instance) {
            g_instance->OnMapLoaded();
        }
    }

    void OnChat(GW::HookStatus* status, const GW::UI::UIMessage message_id, void* wparam, void*)
    {
        if (!g_instance || !wparam) {
            return;
        }
        const wchar_t* message = nullptr;
        switch (message_id) {
            case GW::UI::UIMessage::kWriteToChatLog:
                message = static_cast<GW::UI::UIPacket::kWriteToChatLog*>(wparam)->message;
                break;
            case GW::UI::UIMessage::kPrintChatMessage:
                message = static_cast<GW::UI::UIPacket::kPrintChatMessage*>(wparam)->message;
                break;
            case GW::UI::UIMessage::kLogChatMessage:
                message = static_cast<GW::UI::UIPacket::kLogChatMessage*>(wparam)->message;
                break;
            default:
                return;
        }
        // kWriteToChatLog is the first stage each server message goes through; the later two would double count.
        if (message_id == GW::UI::UIMessage::kWriteToChatLog) {
            g_instance->OnChestMessage(message);
        }
        if (g_instance->OnChatMessage(message)) {
            status->blocked = true;
        }
    }

    void OnWorldAction(GW::HookStatus*, GW::UI::UIMessage, void* wparam, void*)
    {
        const auto* action = static_cast<GW::UI::UIPacket::kSendWorldAction*>(wparam);
        if (g_instance && action && action->action_id == GW::WorldActionId::InteractGadget) {
            g_instance->OnGadgetInteract(action->agent_id);
        }
    }

    void __cdecl OnDecoded(void* param, const wchar_t* decoded)
    {
        if (g_instance) {
            g_instance->OnStringDecoded(reinterpret_cast<uintptr_t>(param), decoded);
        }
    }

    std::string WideToUtf8(const wchar_t* str)
    {
        if (!str) {
            return "";
        }
        const int len = WideCharToMultiByte(CP_UTF8, 0, str, -1, nullptr, 0, nullptr, nullptr);
        if (len <= 1) {
            return "";
        }
        std::string out(static_cast<size_t>(len) - 1, '\0');
        WideCharToMultiByte(CP_UTF8, 0, str, -1, out.data(), len, nullptr, nullptr);
        return out;
    }

    const wchar_t* SkipNumericArg(const wchar_t* p)
    {
        while (*p & 0x8000) {
            p++;
        }
        return *p ? p + 1 : p;
    }

    const wchar_t* FindArgEnd(const wchar_t* p)
    {
        while (*p && *p != ARG_END) {
            const auto c = *p++;
            if (c == ARG_LITERAL) {
                while (*p && *p != ARG_END) {
                    p++;
                }
                if (*p) {
                    p++;
                }
            }
            else if (c >= ARG_FIRST && c <= 0x10E) {
                p = FindArgEnd(p);
                if (*p) {
                    p++;
                }
            }
            else if ((c >= 0x101 && c <= 0x106) || c == ARG_PLAYER_NUMBER) {
                p = SkipNumericArg(p);
            }
        }
        return p;
    }

    std::string ReservedNameFromMessage(const wchar_t* message)
    {
        uint32_t player_number = 0;
        const wchar_t* p = message + 1;
        while (*p) {
            const auto c = *p++;
            if (c >= ARG_FIRST && c <= 0x10E) {
                const auto* end = FindArgEnd(p);
                p = *end ? end + 1 : end;
            }
            else if (c == ARG_PLAYER_NUMBER) {
                player_number = *p >= 0x100 ? *p - 0x100u : 0;
                p = SkipNumericArg(p);
            }
            else if (c == PLAYER_NAME_TOKEN && *p == ARG_LITERAL) {
                const auto* name_start = ++p;
                while (*p && *p != ARG_END) {
                    p++;
                }
                return WideToUtf8(std::wstring(name_start, p).c_str());
            }
        }
        if (!player_number) {
            return "";
        }
        const wchar_t* name = GW::PlayerMgr::GetPlayerName(player_number);
        return name && *name ? WideToUtf8(name) : "player #" + std::to_string(player_number);
    }

    std::string StripMarkupToSingleLine(const std::string& raw)
    {
        std::string out;
        bool in_tag = false;
        for (const char c : raw) {
            if (c == '<') {
                in_tag = true;
            }
            else if (c == '>') {
                in_tag = false;
            }
            else if (!in_tag) {
                if (c == '\n' || c == '\r') {
                    if (!out.empty() && !out.ends_with(" | ")) {
                        out += " | ";
                    }
                }
                else {
                    out += c;
                }
            }
        }
        while (out.ends_with(" | ")) {
            out.erase(out.size() - 3);
        }
        return out;
    }

    uint32_t ExtractEncodedValue(const wchar_t* msg)
    {
        for (size_t i = 0; msg[i]; i++) {
            if (msg[i] == 0x101 && msg[i + 1] >= 0x100) {
                return GW::UI::EncStrToUInt32(&msg[i + 1]);
            }
        }
        return 0;
    }

    const char* FavorLabel(const FavorState state)
    {
        switch (state) {
            case FavorState::Active: return "yes";
            case FavorState::Inactive: return "no";
            case FavorState::Unknown: return "unknown";
        }
        return "unknown";
    }

    std::string RarityFromTag(std::string tag)
    {
        if (tag.starts_with("Item")) {
            tag.erase(0, 4);
        }
        if (tag == "Common") return "White";
        if (tag == "Enhance") return "Blue";
        if (tag == "Uncommon") return "Purple";
        if (tag == "Rare") return "Gold";
        if (tag == "Unique" || tag == "UniquePvp") return "Green";
        return tag;
    }

    int RarityRank(const std::string& rarity)
    {
        for (int i = 0; i < static_cast<int>(std::size(RARITY_ORDER)); i++) {
            if (rarity == RARITY_ORDER[i]) {
                return i;
            }
        }
        return -1;
    }

    ImU32 ArgbToImU32(const uint32_t argb)
    {
        return IM_COL32((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF);
    }

    ImVec4 RarityColor(const std::string& rarity)
    {
        using namespace GW::Chat::TextColor;
        auto argb = ColorItemCommon;
        if (rarity == "Blue") argb = ColorItemEnhance;
        if (rarity == "Purple") argb = ColorItemUncommon;
        if (rarity == "Gold") argb = ColorItemRare;
        if (rarity == "Green") argb = ColorItemUnique;
        return ImGui::ColorConvertU32ToFloat4(ArgbToImU32(argb));
    }

    const char* ItemTypeLabel(const uint32_t raw)
    {
        using GW::Constants::ItemType;
        switch (static_cast<ItemType>(raw)) {
            case ItemType::Salvage: return "Armor";
            case ItemType::Axe: return "Axe";
            case ItemType::Bag: return "Bag";
            case ItemType::Boots: return "Boots";
            case ItemType::Bow: return "Bow";
            case ItemType::Bundle: return "Bundle";
            case ItemType::Chestpiece: return "Chestpiece";
            case ItemType::Rune_Mod: return "Rune/Mod";
            case ItemType::Usable: return "Usable";
            case ItemType::Dye: return "Dye";
            case ItemType::Materials_Zcoins: return "Material";
            case ItemType::Offhand: return "Offhand";
            case ItemType::Gloves: return "Gloves";
            case ItemType::Hammer: return "Hammer";
            case ItemType::Headpiece: return "Headpiece";
            case ItemType::CC_Shards: return "CC Shards";
            case ItemType::Key: return "Key";
            case ItemType::Leggings: return "Leggings";
            case ItemType::Gold_Coin: return "Gold";
            case ItemType::Quest_Item: return "Quest Item";
            case ItemType::Wand: return "Wand";
            case ItemType::Shield: return "Shield";
            case ItemType::Staff: return "Staff";
            case ItemType::Sword: return "Sword";
            case ItemType::Kit: return "Kit";
            case ItemType::Trophy: return "Trophy";
            case ItemType::Scroll: return "Scroll";
            case ItemType::Daggers: return "Daggers";
            case ItemType::Present: return "Present";
            case ItemType::Minipet: return "Minipet";
            case ItemType::Scythe: return "Scythe";
            case ItemType::Spear: return "Spear";
            case ItemType::Storybook: return "Storybook";
            case ItemType::Costume: return "Costume";
            case ItemType::Costume_Headpiece: return "Costume Headpiece";
            default: return "Unknown";
        }
    }

    const char* ProfessionLabel(const uint32_t raw)
    {
        constexpr const char* labels[] = {"", "Warrior", "Ranger", "Monk", "Necromancer", "Mesmer",
            "Elementalist", "Assassin", "Ritualist", "Paragon", "Dervish"};
        return raw < std::size(labels) ? labels[raw] : "?";
    }

    const char* AttributeLabel(const uint32_t raw)
    {
        using GW::Constants::AttributeByte;
        switch (static_cast<AttributeByte>(raw)) {
            case AttributeByte::FastCasting: return "Fast Casting";
            case AttributeByte::IllusionMagic: return "Illusion Magic";
            case AttributeByte::DominationMagic: return "Domination Magic";
            case AttributeByte::InspirationMagic: return "Inspiration Magic";
            case AttributeByte::BloodMagic: return "Blood Magic";
            case AttributeByte::DeathMagic: return "Death Magic";
            case AttributeByte::SoulReaping: return "Soul Reaping";
            case AttributeByte::Curses: return "Curses";
            case AttributeByte::AirMagic: return "Air Magic";
            case AttributeByte::EarthMagic: return "Earth Magic";
            case AttributeByte::FireMagic: return "Fire Magic";
            case AttributeByte::WaterMagic: return "Water Magic";
            case AttributeByte::EnergyStorage: return "Energy Storage";
            case AttributeByte::HealingPrayers: return "Healing Prayers";
            case AttributeByte::SmitingPrayers: return "Smiting Prayers";
            case AttributeByte::ProtectionPrayers: return "Protection Prayers";
            case AttributeByte::DivineFavor: return "Divine Favor";
            case AttributeByte::Strength: return "Strength";
            case AttributeByte::AxeMastery: return "Axe Mastery";
            case AttributeByte::HammerMastery: return "Hammer Mastery";
            case AttributeByte::Swordsmanship: return "Swordsmanship";
            case AttributeByte::Tactics: return "Tactics";
            case AttributeByte::BeastMastery: return "Beast Mastery";
            case AttributeByte::Expertise: return "Expertise";
            case AttributeByte::WildernessSurvival: return "Wilderness Survival";
            case AttributeByte::Marksmanship: return "Marksmanship";
            case AttributeByte::DaggerMastery: return "Dagger Mastery";
            case AttributeByte::DeadlyArts: return "Deadly Arts";
            case AttributeByte::ShadowArts: return "Shadow Arts";
            case AttributeByte::Communing: return "Communing";
            case AttributeByte::RestorationMagic: return "Restoration Magic";
            case AttributeByte::ChannelingMagic: return "Channeling Magic";
            case AttributeByte::CriticalStrikes: return "Critical Strikes";
            case AttributeByte::SpawningPower: return "Spawning Power";
            case AttributeByte::SpearMastery: return "Spear Mastery";
            case AttributeByte::Command: return "Command";
            case AttributeByte::Motivation: return "Motivation";
            case AttributeByte::Leadership: return "Leadership";
            case AttributeByte::ScytheMastery: return "Scythe Mastery";
            case AttributeByte::WindPrayers: return "Wind Prayers";
            case AttributeByte::EarthPrayers: return "Earth Prayers";
            case AttributeByte::Mysticism: return "Mysticism";
            case AttributeByte::None: return "None";
            default: return "Unknown";
        }
    }

    const char* DamageTypeLabel(const uint32_t raw)
    {
        constexpr const char* labels[] = {"Blunt", "Piercing", "Slashing", "Cold", "Lightning", "Fire", "Chaos",
            "Dark", "Holy", "Nature", "Sacrifice", "Earth", "Generic", "Dark"};
        return raw < std::size(labels) ? labels[raw] : "";
    }

    const GW::ItemModifier* FindModifier(const std::vector<GW::ItemModifier>& mods, const uint32_t identifier)
    {
        const auto it = std::ranges::find_if(mods, [identifier](const GW::ItemModifier& m) { return m.identifier() == identifier; });
        return it == mods.end() ? nullptr : &*it;
    }

    std::string FormatRawMods(const std::vector<GW::ItemModifier>& mods)
    {
        std::string out;
        for (const auto& mod : mods) {
            if (!out.empty()) {
                out += "; ";
            }
            char buf[32];
            std::snprintf(buf, sizeof(buf), "0x%x:%u,%u", mod.identifier(), mod.arg1(), mod.arg2());
            out += buf;
        }
        return out;
    }

    std::string CsvField(const std::string& raw, const char sep)
    {
        if (raw.find_first_of(std::string{sep, '"', '\n'}) == std::string::npos) {
            return raw;
        }
        std::string out = "\"";
        for (const char c : raw) {
            if (c == '"') {
                out += '"';
            }
            out += c;
        }
        out += '"';
        return out;
    }

    std::string JsonString(const std::string& raw)
    {
        std::string out = "\"";
        for (const char c : raw) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            }
            else if (static_cast<unsigned char>(c) < 0x20) {
                out += ' ';
            }
            else if (c == '<') {
                out += "\\u003c";
            }
            else {
                out += c;
            }
        }
        return out + "\"";
    }

    std::vector<std::string> SplitCsvLine(const std::string& line, const char sep)
    {
        std::vector<std::string> fields(1);
        bool quoted = false;
        for (size_t i = 0; i < line.size(); ++i) {
            const char c = line[i];
            if (quoted) {
                if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') {
                    fields.back() += '"';
                    ++i;
                }
                else if (c == '"') {
                    quoted = false;
                }
                else {
                    fields.back() += c;
                }
            }
            else if (c == '"') {
                quoted = true;
            }
            else if (c == sep) {
                fields.emplace_back();
            }
            else if (c != '\r') {
                fields.back() += c;
            }
        }
        return fields;
    }

    std::string ReadWholeFile(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::string MapNameFromShape(const std::string& json)
    {
        constexpr std::string_view key = "\"map_name\":\"";
        const auto start = json.find(key);
        if (start == std::string::npos) {
            return {};
        }
        const auto end = json.find('"', start + key.size());
        return end == std::string::npos ? std::string{} : json.substr(start + key.size(), end - start - key.size());
    }

    std::pair<uint32_t, std::string> ReadShapeHeader(const std::filesystem::path& path)
    {
        constexpr std::string_view key = "{\"map_id\":";
        std::string head(512, '\0');
        std::ifstream in(path, std::ios::binary);
        in.read(head.data(), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<size_t>(in.gcount()));
        if (!head.starts_with(key)) {
            return {};
        }
        return {std::strtoul(head.c_str() + key.size(), nullptr, 10), MapNameFromShape(head)};
    }

    std::wstring SafeFileName(const std::string& name)
    {
        std::wstring file_name(name.size(), L'\0');
        file_name.resize(MultiByteToWideChar(CP_UTF8, 0, name.data(), static_cast<int>(name.size()), file_name.data(), static_cast<int>(file_name.size())));
        for (auto& c : file_name) {
            if (wcschr(L"<>:\"/\\|?*", c) || c < L' ') {
                c = L'_';
            }
        }
        return file_name;
    }

    std::filesystem::path NewShapePath(const std::filesystem::path& folder, const uint32_t map_id, const std::string& name)
    {
        if (name.empty()) {
            return folder / (L"map_" + std::to_wstring(map_id) + L".json");
        }
        const auto file_name = SafeFileName(name);
        const auto path = folder / (file_name + L".json");
        std::error_code ec;
        return std::filesystem::exists(path, ec) ? folder / (file_name + L" (" + std::to_wstring(map_id) + L").json") : path;
    }

    // Opened with no sharing so several game clients (or Excel) never write the same file at once; false = busy, retry later.
    bool EditFileLocked(const std::filesystem::path& path, const std::function<bool(std::string&)>& edit)
    {
        const auto handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            return false;
        }
        LARGE_INTEGER size{};
        bool ok = GetFileSizeEx(handle, &size) != 0;
        std::string content(ok ? static_cast<size_t>(size.QuadPart) : 0, '\0');
        DWORD read = 0;
        ok = ok && (content.empty() || (ReadFile(handle, content.data(), static_cast<DWORD>(content.size()), &read, nullptr) && read == content.size()));
        if (ok) {
            const auto before = content;
            if (edit(content) && content != before) {
                const size_t keep = content.starts_with(before) ? before.size() : 0;
                LARGE_INTEGER at{};
                at.QuadPart = static_cast<LONGLONG>(keep);
                const auto to_write = static_cast<DWORD>(content.size() - keep);
                DWORD written = 0;
                ok = SetFilePointerEx(handle, at, nullptr, FILE_BEGIN) && WriteFile(handle, content.data() + keep, to_write, &written, nullptr)
                     && written == to_write && SetEndOfFile(handle);
            }
        }
        CloseHandle(handle);
        return ok;
    }

    std::vector<std::string> SplitLines(const std::string& content)
    {
        std::vector<std::string> lines;
        size_t start = 0;
        while (start < content.size()) {
            auto end = content.find('\n', start);
            if (end == std::string::npos) {
                end = content.size();
            }
            auto line = content.substr(start, end - start);
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            lines.push_back(std::move(line));
            start = end + 1;
        }
        return lines;
    }

    std::string JoinCsv(const std::vector<std::string>& fields, const char sep)
    {
        std::string line;
        for (size_t i = 0; i < fields.size(); i++) {
            if (i) {
                line += sep;
            }
            line += CsvField(fields[i], sep);
        }
        return line;
    }

    struct CsvTable {
        char sep = ',';
        std::vector<std::string> header;
        size_t first_row = 0;
        size_t Column(const std::string_view name) const
        {
            const auto it = std::ranges::find(header, name);
            return it == header.end() ? SIZE_MAX : static_cast<size_t>(it - header.begin());
        }
    };

    CsvTable ReadCsvHeader(const std::vector<std::string>& lines, const char default_sep)
    {
        CsvTable table;
        table.sep = default_sep;
        for (size_t i = 0; i < lines.size(); i++) {
            if (lines[i].starts_with("sep=") && lines[i].size() > 4) {
                table.sep = lines[i][4];
                continue;
            }
            table.header = SplitCsvLine(lines[i], table.sep);
            table.first_row = i + 1;
            break;
        }
        return table;
    }

    uint32_t FirstMapIdInCsv(const std::filesystem::path& path, const char default_sep)
    {
        std::ifstream in(path, std::ios::binary);
        std::vector<std::string> lines;
        std::string line;
        while (lines.size() < 3 && std::getline(in, line)) {
            lines.push_back(line);
        }
        const auto table = ReadCsvHeader(lines, default_sep);
        const auto col_map = table.Column("map_id");
        if (col_map == SIZE_MAX || table.first_row >= lines.size()) {
            return 0;
        }
        const auto row = SplitCsvLine(lines[table.first_row], table.sep);
        return col_map < row.size() ? std::strtoul(row[col_map].c_str(), nullptr, 10) : 0;
    }

    const char* ItemRarity(const GW::Item& item)
    {
        if (item.interaction & INTERACTION_GREEN) return "Green";
        if (item.interaction & INTERACTION_PURPLE) return "Purple";
        if (item.interaction & INTERACTION_GOLD) return "Gold";
        if (item.single_item_name && item.single_item_name[0] == BLUE_NAME_TAG) return "Blue";
        return "White";
    }

    bool NeedsIdentifying(const GW::Item& item)
    {
        using GW::Constants::ItemType;
        if (item.interaction & (INTERACTION_IDENTIFIED | INTERACTION_GREEN)) {
            return false;
        }
        switch (item.type) {
            case ItemType::Bundle:
            case ItemType::Usable:
            case ItemType::Quest_Item:
            case ItemType::Storybook:
                return false;
            default:
                return item.model_file_id != NEVER_IDENTIFIED_MODEL_FILE;
        }
    }

    const GW::ItemModifier* FindItemModifier(const GW::Item& item, const uint32_t identifier)
    {
        for (uint32_t i = 0; item.mod_struct && i < item.mod_struct_size; i++) {
            if (item.mod_struct[i].identifier() == identifier) {
                return &item.mod_struct[i];
            }
        }
        return nullptr;
    }

    bool IsIdentificationKit(const GW::Item& item)
    {
        const auto* kit = FindItemModifier(item, MOD_KIT);
        return kit && kit->arg1() == KIT_IDENTIFY;
    }

    uint32_t KitUses(const GW::Item& item)
    {
        const auto* uses = FindItemModifier(item, MOD_USES);
        return (uses ? uses->arg2() : 1) * item.quantity;
    }

    std::set<std::string> SplitRawMods(const std::string& raw)
    {
        std::set<std::string> out;
        size_t start = 0;
        while (start < raw.size()) {
            auto end = raw.find("; ", start);
            if (end == std::string::npos) {
                end = raw.size();
            }
            out.insert(raw.substr(start, end - start));
            start = end + 2;
        }
        return out;
    }

    float Distance(const float ax, const float ay, const float bx, const float by)
    {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    std::string Num(const auto value)
    {
        return std::to_string(value);
    }

    std::string Rounded(const double value)
    {
        return std::to_string(std::llround(value));
    }

    std::string DateString(const SYSTEMTIME& st)
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
        return buf;
    }

    std::string TimeString(const SYSTEMTIME& st)
    {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    std::string DurationString(const double seconds)
    {
        const auto total = static_cast<long long>(seconds);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%lldm%02llds", total / 60, total % 60);
        return buf;
    }

    uint32_t RetentionPct(const uint32_t opened_with_lockpick, const uint32_t broken)
    {
        return opened_with_lockpick ? static_cast<uint32_t>(std::lround(100.0 * (opened_with_lockpick - broken) / opened_with_lockpick)) : 0;
    }
}


DLLAPI ToolboxPlugin* ToolboxPluginInstance()
{
    static ChestRunLogger instance;
    return &instance;
}

void ChestRunLogger::Initialize(ImGuiContext* ctx, const ImGuiAllocFns allocator_fns, const HMODULE toolbox_dll)
{
    ToolboxUIPlugin::Initialize(ctx, allocator_fns, toolbox_dll);
    can_show_in_main_window = true;
    g_instance = this;
    session = SessionStats{};
    session.start = TIMER_INIT();

    wchar_t list_sep[4] = {};
    if (GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SLIST, list_sep, static_cast<int>(std::size(list_sep))) == 2
        && list_sep[0] > L' ' && list_sep[0] < 0x7F && list_sep[0] != L'"') {
        csv_sep = static_cast<char>(list_sep[0]);
    }
    csv_header = CSV_HEADER;
    std::ranges::replace(csv_header, ';', csv_sep);
    csv_header = "sep=" + std::string(1, csv_sep) + "\n" + csv_header;

    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::AgentState>(&OnAgentState_Entry, OnAgentState);
    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::AgentAdd>(&OnAgentAdd_Entry, OnAgentAdd);
    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::ItemUpdateOwner>(&OnItemUpdateOwner_Entry, OnItemUpdateOwner);
    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::ItemGeneral_ReuseID>(&OnItemReuseId_Entry, OnItemReuseId);
    GW::StoC::RegisterPacketCallback<GW::Packet::StoC::MapLoaded>(&OnMapLoad_Entry, OnMapLoad);
    for (const auto message_id : {GW::UI::UIMessage::kPrintChatMessage, GW::UI::UIMessage::kLogChatMessage, GW::UI::UIMessage::kWriteToChatLog}) {
        GW::UI::RegisterUIMessageCallback(&OnChat_Entry, message_id, OnChat, -0x4600);
    }
    GW::UI::RegisterUIMessageCallback(&OnWorldAction_Entry, GW::UI::UIMessage::kSendWorldAction, OnWorldAction);
}

void ChestRunLogger::SignalTerminate()
{
    ToolboxUIPlugin::SignalTerminate();
    GW::StoC::RemoveCallback<GW::Packet::StoC::AgentState>(&OnAgentState_Entry);
    GW::StoC::RemoveCallback<GW::Packet::StoC::AgentAdd>(&OnAgentAdd_Entry);
    GW::StoC::RemoveCallback<GW::Packet::StoC::ItemUpdateOwner>(&OnItemUpdateOwner_Entry);
    GW::StoC::RemoveCallback<GW::Packet::StoC::ItemGeneral_ReuseID>(&OnItemReuseId_Entry);
    GW::StoC::RemoveCallback<GW::Packet::StoC::MapLoaded>(&OnMapLoad_Entry);
    GW::UI::RemoveUIMessageCallback(&OnChat_Entry);
    GW::UI::RemoveUIMessageCallback(&OnWorldAction_Entry);
    EndRun();
    terminating = true;
    terminate_requested_at = TIMER_INIT();
    // Still locked at unload: save to a side file rather than dropping the lines.
    if (!unwritten_lines.empty()) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        wchar_t suffix[48];
        std::swprintf(suffix, std::size(suffix), L"_unsaved_%04d-%02d-%02d_%02d%02d%02d.csv", st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond);
        decltype(unwritten_lines) side_files;
        for (auto& [path, lines] : unwritten_lines) {
            side_files[path.parent_path() / (path.stem().wstring() + suffix)] = std::move(lines);
        }
        unwritten_lines = std::move(side_files);
        checked_headers.clear();
        FlushCsvLines();
    }
}

bool ChestRunLogger::CanTerminate()
{
    // GW still holds a pointer to OnDecoded for each in-flight decode; unloading before they land would crash.
    if (outstanding_decodes == 0 || TIMER_DIFF(terminate_requested_at) >= TERMINATE_DECODE_TIMEOUT_MS) {
        g_instance = nullptr;
        return true;
    }
    return false;
}

void ChestRunLogger::LoadSettings(const wchar_t* folder)
{
    ToolboxUIPlugin::LoadSettings(folder);
    csv_folder = std::filesystem::path(folder) / L"ChestRunLogger";
    runs_folder = csv_folder / L"runs";
    LoadExits();
}

void ChestRunLogger::SaveSettings(const wchar_t* folder)
{
    ToolboxUIPlugin::SaveSettings(folder);
}

void ChestRunLogger::Decode(const std::wstring& enc, const uintptr_t id, const uintptr_t slot)
{
    if (enc.empty()) {
        return;
    }
    ++outstanding_decodes;
    GW::UI::AsyncDecodeStr(enc.c_str(), OnDecoded, reinterpret_cast<void*>(id << DECODE_SLOT_BITS | slot));
}

uint32_t ChestRunLogger::CountKeys() const
{
    uint32_t count = 0;
    for (const auto bag_id : INVENTORY_BAGS) {
        const auto* bag = GW::Items::GetBag(bag_id);
        if (!bag) {
            continue;
        }
        for (const auto* item : bag->items) {
            if (item && item->type == GW::Constants::ItemType::Key && item->model_id != GW::Constants::ItemID::Lockpick) {
                count += item->quantity;
            }
        }
    }
    return count;
}

std::string ChestRunLogger::PlayerName(const uint32_t agent_id) const
{
    if (const auto* players = GW::PlayerMgr::GetPlayerArray()) {
        for (const auto& player : *players) {
            if (player.agent_id == agent_id && player.name && *player.name) {
                return WideToUtf8(player.name);
            }
        }
    }
    return "agent #" + std::to_string(agent_id);
}

std::string ChestRunLogger::MyName() const
{
    const auto me = GW::Agents::GetControlledCharacterId();
    auto name = me ? PlayerName(me) : std::string{};
    return name.starts_with("agent #") ? std::string{} : name;
}

void ChestRunLogger::StartRun(const bool partial)
{
    run = ChestRun{};
    run.active = true;
    run.partial = partial;
    run.start = TIMER_INIT();
    GetLocalTime(&run.started);
    char id_buf[32];
    std::snprintf(id_buf, sizeof(id_buf), "%04d%02d%02d-%02d%02d%02d", run.started.wYear, run.started.wMonth, run.started.wDay,
        run.started.wHour, run.started.wMinute, run.started.wSecond);
    run.id = id_buf;
    run.map_id = current_map_id;
    run.map_name = map_name_for == current_map_id ? map_name : L"";
    run.hard_mode = hard_mode;
    run.lockpicks_start = GW::Items::CountItemByModelId(GW::Constants::ItemID::Lockpick);
    lockpicks_now = run.lockpicks_start;
    keys_now = CountKeys();
    interact = {};
    ScanChestSpawns();
}

void ChestRunLogger::ExportMapShape(const bool overwrite)
{
    const auto* planes = GW::Map::GetPathingMap();
    if (!planes || !planes->size() || !current_map_id) {
        return;
    }
    RefreshExportedMaps();
    const auto saved = std::ranges::find(exported_maps, current_map_id, &ExportedMap::map_id);
    if (!overwrite && saved != exported_maps.end()) {
        return;
    }
    auto name = map_name_for == current_map_id ? WideToUtf8(map_name.c_str()) : std::string{};
    std::erase_if(name, [](const char c) { return c == '"' || c == '\\'; });
    const auto folder = csv_folder / L"maps";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const auto path = saved != exported_maps.end() ? saved->path : NewShapePath(folder, current_map_id, name);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return;
    }
    out << "{\"map_id\":" << current_map_id << ",\"map_name\":\"" << name << "\",\"planes\":[";
    bool first_plane = true;
    for (const auto& plane : *planes) {
        out << (first_plane ? "" : ",") << "[";
        first_plane = false;
        for (uint32_t i = 0; i < plane.trapezoid_count; ++i) {
            const auto& t = plane.trapezoids[i];
            out << (i ? "," : "") << "[" << std::lround(t.XTL) << "," << std::lround(t.XTR) << "," << std::lround(t.YT) << ","
                << std::lround(t.XBL) << "," << std::lround(t.XBR) << "," << std::lround(t.YB) << "]";
        }
        out << "]";
    }
    out << "],\"portals\":[";
    ReadPortals();
    for (size_t i = 0; i < portals.size(); ++i) {
        out << (i ? "," : "") << "[" << std::lround(portals[i].x) << "," << std::lround(portals[i].y) << "]";
    }
    out << "]}";
}

void ChestRunLogger::ReadPortals()
{
    const auto* map_context = GW::GetMapContext();
    const auto* props = map_context && map_context->props ? &map_context->props->propArray : nullptr;
    if (!props || !props->size()) {
        return;
    }
    portals.clear();
    for (size_t i = 0; i < props->size(); ++i) {
        const auto* prop = (*props)[i];
        const auto* hash = prop && prop->model_info ? prop->model_info->model_file_name : nullptr;
        if (!hash || hash[0] <= 0xff || hash[1] <= 0xff) {
            continue;
        }
        const auto file_id = (hash[0] - 0xff00ffu) + static_cast<uint32_t>(hash[1]) * 0xff00u;
        if (file_id == 0x4e6b2 || file_id == 0x3c5ac || file_id == 0xa825) {
            portals.push_back({prop->position.x, prop->position.y});
        }
    }
    portals_for_map = current_map_id;
    portals_in_explorable = in_explorable;
    if (in_explorable) {
        GuessExits();
    }
}

void ChestRunLogger::GuessExits()
{
    pending_guesses.clear();
    const auto* map_context = GW::GetMapContext();
    const auto* here = GW::Map::GetMapInfo(static_cast<GW::Constants::MapID>(current_map_id));
    if (!map_context || !here || portals.empty()) {
        return;
    }
    const auto here_bounds = WorldMapBounds(*here);
    const auto anchor_x = here_bounds.x0 - map_context->start_pos.x / GAME_UNITS_PER_WORLD_MAP_UNIT;
    const auto anchor_y = here_bounds.y0 + map_context->end_pos.y / GAME_UNITS_PER_WORLD_MAP_UNIT + 1.f;
    std::vector<std::pair<uint32_t, const GW::AreaInfo*>> candidates;
    for (uint32_t id = 1; id < static_cast<uint32_t>(GW::Constants::MapID::Count); ++id) {
        const auto* info = GW::Map::GetMapInfo(static_cast<GW::Constants::MapID>(id));
        if (id != current_map_id && info && info->continent == here->continent && CanLeadTo(*info)) {
            candidates.emplace_back(id, info);
        }
    }
    std::vector<std::vector<uint32_t>> best_per_portal;
    for (const auto& portal : portals) {
        const auto wx = portal.x / GAME_UNITS_PER_WORLD_MAP_UNIT + anchor_x;
        const auto wy = -portal.y / GAME_UNITS_PER_WORLD_MAP_UNIT + anchor_y;
        auto nearest_town = MAX_TOWN_ICON_DISTANCE;
        uint32_t town_id = 0;
        std::vector<std::pair<float, uint32_t>> areas_inside;
        std::vector<std::pair<float, uint32_t>> areas_beside;
        for (const auto& [id, info] : candidates) {
            if (!IsTown(*info)) {
                if (const auto score = ScoreArea(*info, wx, wy); score.distance < FLT_MAX) {
                    (score.inside ? areas_inside : areas_beside).emplace_back(score.distance, id);
                }
                continue;
            }
            if (!info->x && !info->y) {
                continue;
            }
            if (const auto distance = std::hypot(wx - static_cast<float>(info->x), wy - static_cast<float>(info->y)); distance < nearest_town) {
                nearest_town = distance;
                town_id = id;
            }
        }
        auto& best = best_per_portal.emplace_back();
        if (town_id) {
            best.push_back(town_id);
            continue;
        }
        auto& areas = areas_inside.empty() ? areas_beside : areas_inside;
        std::ranges::sort(areas);
        for (const auto& [score, id] : areas) {
            if (score <= areas.front().first + SAME_SCORE_MARGIN) {
                best.push_back(id);
            }
        }
    }
    std::set<uint32_t> claimed;
    for (const auto& best : best_per_portal) {
        if (best.size() == 1) {
            claimed.insert(best.front());
        }
    }
    for (size_t i = 0; i < portals.size(); ++i) {
        auto best = best_per_portal[i];
        if (best.size() > 1) {
            std::erase_if(best, [&](const uint32_t id) { return claimed.contains(id); });
        }
        if (best.size() != 1) {
            continue;
        }
        const auto destination_id = best.front();
        const auto x = static_cast<int>(std::lround(portals[i].x));
        const auto y = static_cast<int>(std::lround(portals[i].y));
        if (const auto known = guess_names.find(destination_id); known != guess_names.end()) {
            ApplyGuess(current_map_id, x, y, known->second);
            continue;
        }
        pending_guesses.push_back({current_map_id, x, y, destination_id});
        wchar_t enc[8] = {};
        const auto* info = GW::Map::GetMapInfo(static_cast<GW::Constants::MapID>(destination_id));
        if (info && GW::UI::UInt32ToEncStr(info->name_id, enc, std::size(enc))) {
            Decode(enc, destination_id, DecodeGuessName);
        }
    }
}

void ChestRunLogger::ApplyGuess(const uint32_t map_id, const int x, const int y, const std::string& destination)
{
    if (destination.empty()) {
        return;
    }
    ChangeExits([&] {
        const auto known = std::ranges::find_if(exits, [&](const MapExit& e) {
            return e.map_id == map_id && std::abs(e.x - x) <= SAME_PORTAL_RANGE && std::abs(e.y - y) <= SAME_PORTAL_RANGE;
        });
        if (known == exits.end()) {
            exits.push_back({map_id, x, y, {}, destination});
            return true;
        }
        if (known->guess == destination) {
            return false;
        }
        known->guess = destination;
        return true;
    });
}

const GW::Vec2f* ChestRunLogger::NearestPortal(const float x, const float y, const float max_distance) const
{
    const GW::Vec2f* nearest = nullptr;
    auto best = max_distance;
    for (const auto& portal : portals) {
        const auto distance = Distance(x, y, portal.x, portal.y);
        if (distance < best) {
            best = distance;
            nearest = &portal;
        }
    }
    return nearest;
}

void ChestRunLogger::ParseExits(const std::string& content)
{
    exits.clear();
    const auto lines = SplitLines(content);
    for (size_t i = 1; i < lines.size(); ++i) {
        const auto fields = SplitCsvLine(lines[i], ';');
        const auto guess = fields.size() > 4 ? fields[4] : std::string{};
        if (fields.size() < 4 || (fields[3].empty() && guess.empty())) {
            continue;
        }
        exits.push_back({static_cast<uint32_t>(std::strtoul(fields[0].c_str(), nullptr, 10)), std::atoi(fields[1].c_str()),
            std::atoi(fields[2].c_str()), fields[3], guess, fields.size() > 5 && fields[5] == "1"});
    }
}

void ChestRunLogger::LoadExits()
{
    std::ifstream in(csv_folder / L"maps" / L"exits.csv", std::ios::binary);
    if (!in.is_open()) {
        return;
    }
    std::ostringstream text;
    text << in.rdbuf();
    ParseExits(text.str());
}

// Every game client edits this file, so each change starts from what is on disk instead of this client's copy.
bool ChestRunLogger::ChangeExits(const std::function<bool()>& change)
{
    const auto folder = csv_folder / L"maps";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const auto edit = [this, &change](std::string& content) {
        ParseExits(content);
        if (!change()) {
            return false;
        }
        content = "map_id;portal_x;portal_y;leads_to;world_map_guess;typed_by_hand\r\n";
        for (const auto& exit : exits) {
            content += Num(exit.map_id) + ';' + Num(exit.x) + ';' + Num(exit.y) + ';' + CsvField(exit.destination, ';') + ';'
                       + CsvField(exit.guess, ';') + ';' + (exit.typed ? "1" : "") + "\r\n";
        }
        return true;
    };
    for (int attempt = 0; attempt < EXITS_LOCK_ATTEMPTS; ++attempt) {
        if (EditFileLocked(folder / L"exits.csv", edit)) {
            return true;
        }
        Sleep(EXITS_LOCK_WAIT_MS);
    }
    return false;
}

void ChestRunLogger::RecordExit(const uint32_t map_id, const GW::Vec2f& portal, const std::string& destination, const int same_range)
{
    if (!map_id || destination.empty()) {
        return;
    }
    const auto x = static_cast<int>(std::lround(portal.x));
    const auto y = static_cast<int>(std::lround(portal.y));
    ChangeExits([&] {
        const auto known = std::ranges::find_if(exits, [&](const MapExit& e) {
            return e.map_id == map_id && std::abs(e.x - x) <= same_range && std::abs(e.y - y) <= same_range;
        });
        if (known == exits.end()) {
            exits.push_back({map_id, x, y, destination});
            return true;
        }
        if (known->typed || known->destination == destination) {
            return false;
        }
        known->destination = destination;
        return true;
    });
}

void ChestRunLogger::RenameExit(const uint32_t map_id, const int x, const int y, std::string name)
{
    name.erase(0, name.find_first_not_of(' '));
    name.erase(name.find_last_not_of(' ') + 1);
    auto removed = false;
    const auto saved = ChangeExits([&] {
        const auto exit = std::ranges::find_if(exits, [&](const MapExit& e) { return e.map_id == map_id && e.x == x && e.y == y; });
        if (exit == exits.end()) {
            if (!name.empty()) {
                exits.push_back({map_id, x, y, name, {}, true});
            }
            removed = name.empty();
            return !removed;
        }
        if (name.empty() && exit->guess.empty()) {
            exits.erase(exit);
            removed = true;
            return true;
        }
        exit->destination = name;
        exit->typed = !name.empty();
        return true;
    });
    exit_status = !saved  ? "Not saved: exits.csv is open in another program."
                  : removed ? "Name removed."
                  : name.empty() ? "Back to the world map guess."
                                 : "Saved: " + name;
}

void ChestRunLogger::DrawExitNames(const uint32_t map_id)
{
    if (!ImGui::CollapsingHeader("Exit names")) {
        return;
    }
    if (!exit_edit.active && (TIMER_DIFF(last_exits_load) >= EXITS_RELOAD_MS || listed_portals_for != map_id)) {
        last_exits_load = TIMER_INIT();
        LoadExits();
        listed_portals_for = map_id;
        listed_portals.clear();
        RefreshExportedMaps();
        const auto saved = std::ranges::find(exported_maps, map_id, &ExportedMap::map_id);
        const auto shape = saved == exported_maps.end() ? std::string{} : ReadWholeFile(saved->path);
        constexpr std::string_view key = "\"portals\":[";
        if (const auto at = shape.find(key); at != std::string::npos) {
            const char* p = shape.c_str() + at + key.size();
            while (*p == '[') {
                char* end = nullptr;
                const auto x = static_cast<int>(std::strtol(p + 1, &end, 10));
                const auto y = static_cast<int>(std::strtol(end + 1, &end, 10));
                listed_portals.emplace_back(x, y);
                p = end + 1;
                if (*p == ',') {
                    ++p;
                }
            }
        }
    }
    const auto on_this_map = [map_id](const MapExit& e) { return e.map_id == map_id; };
    std::vector<MapExit> shown_exits;
    std::ranges::copy_if(exits, std::back_inserter(shown_exits), on_this_map);
    for (const auto& [x, y] : listed_portals) {
        const auto named = std::ranges::any_of(shown_exits, [&](const MapExit& e) {
            return std::abs(e.x - x) <= SAME_PORTAL_RANGE && std::abs(e.y - y) <= SAME_PORTAL_RANGE;
        });
        if (!named) {
            shown_exits.push_back({map_id, x, y});
        }
    }
    if (shown_exits.empty()) {
        ImGui::TextDisabled("No portals known for this map yet: go there once with this plugin loaded.");
        return;
    }
    ImGui::TextDisabled("Type the right name and press Enter. Empty the box to remove it. Then press Make spawn map again.");
    if (ImGui::BeginTable("exit_names", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Position", ImGuiTableColumnFlags_WidthFixed, 110.0f);
        ImGui::TableSetupColumn("Leads to", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthFixed, 110.0f);
        ImGui::TableHeadersRow();
        for (const auto& exit : shown_exits) {
            ImGui::PushID(exit.x);
            ImGui::PushID(exit.y);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%d, %d", exit.x, exit.y);
            if (exit.map_id == current_map_id && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%.0f away from you", Distance(static_cast<float>(exit.x), static_cast<float>(exit.y), player_x, player_y));
            }
            ImGui::TableNextColumn();
            const bool editing = exit_edit.active && exit_edit.map_id == map_id && exit_edit.x == exit.x && exit_edit.y == exit.y;
            char name[EXIT_NAME_SIZE];
            std::snprintf(name, sizeof(name), "%s", editing ? exit_edit.name.c_str() : (exit.destination.empty() ? exit.guess : exit.destination).c_str());
            ImGui::SetNextItemWidth(-1.f);
            ImGui::InputText("##name", name, sizeof(name));
            if (ImGui::IsItemActive()) {
                exit_edit = {true, map_id, exit.x, exit.y, name};
            }
            else if (editing) {
                exit_edit = {};
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                RenameExit(map_id, exit.x, exit.y, name);
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(exit.typed                  ? "typed by you"
                                   : !exit.destination.empty() ? "walked through"
                                   : !exit.guess.empty()       ? "map guess"
                                                               : "no name yet");
            ImGui::PopID();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (!exit_status.empty()) {
        ImGui::TextDisabled("%s", exit_status.c_str());
    }
}

void ChestRunLogger::RefreshExportedMaps()
{
    exported_maps.clear();
    const auto folder = csv_folder / L"maps";
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.path().extension() == L".json") {
            files.push_back(entry.path());
        }
    }
    for (auto& path : files) {
        const auto [map_id, name] = ReadShapeHeader(path);
        if (!map_id) {
            continue;
        }
        if (!name.empty() && path.stem() == L"map_" + std::to_wstring(map_id)) {
            const auto named = NewShapePath(folder, map_id, name);
            std::filesystem::rename(path, named, ec);
            if (!ec) {
                path = named;
            }
        }
        exported_maps.push_back({map_id, name.empty() ? "Map " + std::to_string(map_id) : name, path});
    }
    std::ranges::sort(exported_maps, {}, &ExportedMap::name);
}

std::map<ChestRunLogger::SkinKey, std::string> ChestRunLogger::UpdateSkinNames(const std::set<SkinKey>& seen) const
{
    std::map<SkinKey, std::string> names;
    for (const auto& known : WIKI_SKIN_NAMES) {
        names[{std::string(known.item), std::string(known.model_file_id)}] = known.skin;
    }
    const auto path = csv_folder / L"maps" / L"skin_names.csv";
    std::set<SkinKey> listed;
    {
        std::ifstream in(path, std::ios::binary);
        std::string line;
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
                line.pop_back();
            }
            const auto fields = SplitCsvLine(line, line.find(';') == std::string::npos ? ',' : ';');
            if (fields.size() < 2 || !std::strtoul(fields[1].c_str(), nullptr, 10)) {
                continue;
            }
            const SkinKey key{fields[0], fields[1]};
            listed.insert(key);
            if (fields.size() > 2 && !fields[2].empty()) {
                names[key] = fields[2];
            }
        }
    }
    std::map<std::string, std::set<std::string>> skins_by_item;
    for (const auto& [key, skin] : names) {
        skins_by_item[key.first].insert(key.second);
    }
    for (const auto& [item, model_file_id] : seen) {
        skins_by_item[item].insert(model_file_id);
    }
    for (const auto& key : seen) {
        if (skins_by_item[key.first].size() > 1) {
            const auto unlisted = std::ranges::find(ONLY_UNLISTED_SKIN, key.first, [](const auto& entry) { return entry.first; });
            names.try_emplace(key, unlisted == std::end(ONLY_UNLISTED_SKIN) ? std::string_view{} : unlisted->second);
        }
    }
    if (std::ranges::any_of(names, [&listed](const auto& entry) { return !listed.contains(entry.first); })) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "item_name;model_file_id;skin\r\n";
        for (const auto& [key, skin] : names) {
            out << CsvField(key.first, ';') << ';' << key.second << ';' << CsvField(skin, ';') << "\r\n";
        }
    }
    return names;
}

void ChestRunLogger::MakeSpawnMap(const uint32_t map_id)
{
    LoadExits();
    RefreshExportedMaps();
    const auto saved = std::ranges::find(exported_maps, map_id, &ExportedMap::map_id);
    const auto shape = saved == exported_maps.end() ? std::string{} : ReadWholeFile(saved->path);
    if (shape.empty()) {
        spawn_map_status = "No map shape saved for this map yet: go there and press Export map shape.";
        return;
    }
    const auto& name = saved->name;

    std::ifstream csv(RunFilePath(map_id, name), std::ios::binary);
    std::string line;
    char sep = csv_sep;
    std::vector<std::string> header;
    while (std::getline(csv, line)) {
        if (line.starts_with("sep=") && line.size() > 4) {
            sep = line[4];
            continue;
        }
        header = SplitCsvLine(line, sep);
        break;
    }
    const auto column = [&header](const std::string_view name) -> size_t {
        const auto it = std::ranges::find(header, name);
        return it == header.end() ? SIZE_MAX : static_cast<size_t>(it - header.begin());
    };
    const auto col_run = column("run_id"), col_map = column("map_id"), col_mode = column("mode"), col_number = column("chest_number");
    const auto col_x = column("chest_x"), col_y = column("chest_y"), col_item = column("item_name"), col_rarity = column("rarity");
    const auto col_type = column("item_type"), col_opener = column("opened_by"), col_broke = column("lockpick_broke");
    const auto col_req = column("req_value"), col_attribute = column("req_attribute"), col_file = column("model_file_id");
    const auto col_mods = column("identified_mods"), col_mods_raw = column("identified_raw_mods"), col_drop_raw = column("raw_mods");
    const auto col_damage_min = column("damage_min"), col_damage_max = column("damage_max");
    if (col_run == SIZE_MAX || col_map == SIZE_MAX || col_x == SIZE_MAX || col_y == SIZE_MAX || col_item == SIZE_MAX) {
        spawn_map_status = "No runs logged on this map yet (runs\\" + name + ".csv).";
        return;
    }
    const auto needed = std::max({col_run, col_map, col_x, col_y, col_item});

    struct DropSeen {
        size_t skin = 0;
        std::string details;
    };
    struct ChestSeen {
        std::string run;
        long x = 0;
        long y = 0;
        uint32_t items = 0;
        uint32_t golds = 0;
        uint32_t purples = 0;
        bool hard_mode = false;
        std::set<std::string> openers;
        uint32_t lockpick_breaks = 0;
        std::vector<DropSeen> drops;
    };
    struct SkinSeen {
        std::string name;
        std::string type;
        bool hard_mode = false;
        std::string model_file_id;
        uint32_t drops = 0;
        uint32_t golds = 0;
        uint32_t purples = 0;
    };
    struct IdentifiedWeapon {
        size_t skin = 0;
        std::string rarity;
        bool hard_mode = false;
        std::string mods;
        std::string mods_raw;
        std::string drop_raw;
    };
    constexpr std::string_view WEAPON_TYPES[] = {"Axe", "Bow", "Daggers", "Hammer", "Offhand", "Scythe", "Shield", "Spear", "Staff", "Sword", "Wand"};
    std::vector<IdentifiedWeapon> identified_weapons;
    std::vector<ChestSeen> chests;
    std::vector<SkinSeen> skins;
    std::map<std::string, size_t> skin_index;
    std::map<std::string, size_t> chest_index;
    std::set<std::string> modes;
    const auto map_text = std::to_string(map_id);
    while (std::getline(csv, line)) {
        const auto f = SplitCsvLine(line, sep);
        if (f.size() <= needed || f[col_map] != map_text) {
            continue;
        }
        const auto mode = col_mode < f.size() ? f[col_mode] : std::string{};
        if (!mode.empty()) {
            modes.insert(mode);
        }
        const auto row_hard_mode = mode == "HM";
        const auto number = col_number < f.size() ? f[col_number] : std::string{};
        const auto key = f[col_run] + "|" + (number.empty() ? f[col_x] + "," + f[col_y] : number);
        auto [it, added] = chest_index.try_emplace(key, chests.size());
        if (added) {
            chests.push_back({f[col_run], std::strtol(f[col_x].c_str(), nullptr, 10), std::strtol(f[col_y].c_str(), nullptr, 10)});
            chests.back().hard_mode = row_hard_mode;
        }
        auto& chest = chests[it->second];
        if (col_opener < f.size() && chest.openers.insert(f[col_opener]).second && col_broke < f.size() && f[col_broke] == "1") {
            ++chest.lockpick_breaks;
        }
        if (!f[col_item].empty()) {
            const auto rarity = col_rarity < f.size() ? f[col_rarity] : std::string{};
            ++chest.items;
            const auto text_at = [&f](const size_t col) { return JsonString(col < f.size() ? f[col] : std::string{}); };
            const auto model_file_id = col_file < f.size() ? f[col_file] : std::string{};
            chest.golds += rarity == "Gold" ? 1 : 0;
            chest.purples += rarity == "Purple" ? 1 : 0;
            auto [skin_it, new_skin] = skin_index.try_emplace(f[col_item] + "|" + model_file_id + (row_hard_mode ? "|HM" : "|NM"), skins.size());
            if (new_skin) {
                skins.push_back({f[col_item], col_type < f.size() ? f[col_type] : std::string{}, row_hard_mode, model_file_id});
            }
            std::string base_stat;
            if (col_damage_max < f.size() && !f[col_damage_max].empty()) {
                base_stat = (col_damage_min < f.size() ? f[col_damage_min] : std::string{}) + "-" + f[col_damage_max];
            }
            else if (col_drop_raw < f.size()) {
                constexpr std::pair<std::string_view, std::string_view> base_mods[] = {{"0x67c8:", "Energy +"}, {"0xa7b8:", "Armor "}};
                for (const auto& [mod, label] : base_mods) {
                    if (const auto at = f[col_drop_raw].find(mod); at != std::string::npos) {
                        base_stat = std::string(label) + std::to_string(std::strtoul(f[col_drop_raw].c_str() + at + mod.size(), nullptr, 10));
                    }
                }
            }
            chest.drops.push_back({skin_it->second, text_at(col_type) + "," + text_at(col_rarity) + "," + text_at(col_req) + "," + text_at(col_attribute) + ","
                                                        + JsonString(base_stat)});
            const auto mods = col_mods < f.size() ? f[col_mods] : std::string{};
            if (!mods.empty() && std::ranges::find(WEAPON_TYPES, skins[skin_it->second].type) != std::end(WEAPON_TYPES)) {
                identified_weapons.push_back({skin_it->second, rarity, row_hard_mode, mods, col_mods_raw < f.size() ? f[col_mods_raw] : std::string{},
                    col_drop_raw < f.size() ? f[col_drop_raw] : std::string{}});
            }
            auto& skin = skins[skin_it->second];
            ++skin.drops;
            skin.golds += rarity == "Gold" ? 1 : 0;
            skin.purples += rarity == "Purple" ? 1 : 0;
        }
    }

    std::set<SkinKey> seen_skins;
    for (const auto& skin : skins) {
        if (std::strtoul(skin.model_file_id.c_str(), nullptr, 10)) {
            seen_skins.emplace(skin.name, skin.model_file_id);
        }
    }
    const auto skin_names = UpdateSkinNames(seen_skins);
    for (auto& skin : skins) {
        if (const auto known = skin_names.find({skin.name, skin.model_file_id}); known != skin_names.end() && known->second != PLAIN_NAME) {
            skin.name += " (" + (known->second.empty() ? "skin " + skin.model_file_id : known->second) + ")";
        }
    }

    std::string kind = "Explorable area";
    if (modes.contains("NM") && modes.contains("HM")) {
        kind += " \xC2\xB7 Normal and hard mode";
    }
    else if (modes.contains("HM")) {
        kind += " \xC2\xB7 Hard mode";
    }
    else if (modes.contains("NM")) {
        kind += " \xC2\xB7 Normal mode";
    }
    SYSTEMTIME now;
    GetLocalTime(&now);
    char generated[32];
    std::snprintf(generated, sizeof(generated), "%04d-%02d-%02d %02d:%02d", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute);

    std::string data = "{\"name\":" + JsonString(name) + ",\"kind\":" + JsonString(kind) + ",\"generated\":" + JsonString(generated) + ",\"map\":" + shape + ",\"exits\":[";
    bool first = true;
    for (const auto& exit : exits) {
        if (exit.map_id != map_id) {
            continue;
        }
        const auto guessed = exit.destination.empty();
        data += (first ? "[" : ",[") + std::to_string(exit.x) + "," + std::to_string(exit.y) + "," + JsonString(guessed ? exit.guess : exit.destination) + (guessed ? ",1]" : ",0]");
        first = false;
    }
    data += "],\"items\":[";
    for (size_t i = 0; i < skins.size(); ++i) {
        const auto& skin = skins[i];
        data += (i ? ",[" : "[") + JsonString(skin.name) + "," + JsonString(skin.type) + "," + std::to_string(skin.drops) + "," + std::to_string(skin.golds) + ","
                + std::to_string(skin.purples) + (skin.hard_mode ? ",1]" : ",0]");
    }
    data += "],\"chests\":[";
    for (size_t i = 0; i < chests.size(); ++i) {
        const auto& c = chests[i];
        std::string drops;
        for (const auto& drop : c.drops) {
            drops += (drops.empty() ? "[" : ",[") + JsonString(skins[drop.skin].name) + "," + drop.details + "]";
        }
        data += (i ? ",[" : "[") + JsonString(c.run) + "," + std::to_string(c.x) + "," + std::to_string(c.y) + "," + std::to_string(c.items) + "," + std::to_string(c.golds) + ","
                + (c.hard_mode ? "1," : "0,") + std::to_string(c.purples) + "," + std::to_string(c.openers.size()) + "," + std::to_string(c.lockpick_breaks) + ",[" + drops + "]]";
    }
    data += "],\"mods\":[";
    for (size_t i = 0; i < identified_weapons.size(); ++i) {
        const auto& w = identified_weapons[i];
        data += (i ? ",[" : "[") + JsonString(skins[w.skin].name) + "," + JsonString(skins[w.skin].type) + "," + JsonString(w.rarity) + (w.hard_mode ? ",1," : ",0,")
                + JsonString(w.mods) + "," + JsonString(w.mods_raw) + "," + JsonString(w.drop_raw) + "]";
    }
    data += "]}";

    std::string page;
    for (const auto part : SPAWN_MAP_TEMPLATE) {
        page += part;
    }
    const auto slot = page.find("__DATA__");
    if (slot == std::string::npos) {
        spawn_map_status = "Internal error: page template is broken.";
        return;
    }
    page.replace(slot, 8, data);

    auto path = saved->path;
    path.replace_extension(L".html");
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out || !(out << page)) {
        spawn_map_status = "Could not write the spawn map file.";
        return;
    }
    out.close();
    spawn_map_status = "Made " + name + " (" + std::to_string(chests.size()) + " chests).";
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void ChestRunLogger::EndRun()
{
    if (!run.active) {
        return;
    }
    while (!pending_openings.empty()) {
        auto opening = std::move(pending_openings.front());
        pending_openings.pop_front();
        FinalizeOpening(opening);
    }
    run.active = false;

    const auto duration = static_cast<double>(TIMER_DIFF(run.start)) / 1000.0;
    uint32_t locked_seen = 0;
    SYSTEMTIME ended;
    GetLocalTime(&ended);
    for (const auto& chest : run.chests) {
        locked_seen += chest.locked ? 1 : 0;
        if (chest.number || !chest.locked) {
            continue;
        }
        auto fields = RowPrefix(ended, chest);
        fields.resize(fields.size() + OPENER_FIELDS + ITEM_FIELDS);
        QueueCsvLine(std::move(fields));
    }
    if (duration < MIN_RUN_SECONDS && run.chests_opened == 0) {
        return;
    }
    ++session.runs;
    session.run_seconds += duration;
    session.chests_seen += locked_seen;
}

RunChest* ChestRunLogger::FindChest(const uint32_t agent_id)
{
    const auto it = std::ranges::find_if(run.chests, [agent_id](const RunChest& c) { return c.agent_id == agent_id; });
    return it == run.chests.end() ? nullptr : &*it;
}

RunChest& ChestRunLogger::RegisterChest(const GW::AgentGadget& gadget)
{
    if (auto* existing = FindChest(gadget.agent_id)) {
        return *existing;
    }
    RunChest chest;
    chest.agent_id = gadget.agent_id;
    chest.locked = gadget.extra_type == LOCKED_CHEST_EXTRA_TYPE;
    chest.x = gadget.pos.x;
    chest.y = gadget.pos.y;
    chest.z = gadget.z;
    chest.first_seen_seconds = static_cast<double>(TIMER_DIFF(run.start)) / 1000.0;
    if (const wchar_t* enc = GW::Agents::GetAgentEncName(&gadget)) {
        chest.enc_name = enc;
    }
    chest.name_pending = !chest.enc_name.empty();
    const auto enc_name = chest.enc_name;
    run.chests.push_back(std::move(chest));
    Decode(enc_name, gadget.agent_id, DecodeChestName);
    return run.chests.back();
}

void ChestRunLogger::ScanChestSpawns()
{
    last_spawn_scan = TIMER_INIT();
    const auto* agents = GW::Agents::GetAgentArray();
    if (!agents) {
        return;
    }
    for (const auto* agent : *agents) {
        const auto* gadget = agent ? agent->GetAsAgentGadget() : nullptr;
        if (gadget && gadget->extra_type == LOCKED_CHEST_EXTRA_TYPE) {
            RegisterChest(*gadget);
        }
    }
}

void ChestRunLogger::OnGadgetInteract(const uint32_t agent_id)
{
    if (!ShouldLog()) {
        return;
    }
    const auto* agent = GW::Agents::GetAgentByID(agent_id);
    if (!agent || !agent->GetAsAgentGadget()) {
        return;
    }
    if (interact.agent_id == agent_id && TIMER_DIFF(interact.at) < INTERACT_TTL_MS) {
        interact.at = TIMER_INIT();
        return;
    }
    interact = {agent_id, TIMER_INIT(), lockpicks_now, keys_now};
}

void ChestRunLogger::OnItemDropped(const uint32_t item_id, const GW::Vec2f& pos)
{
    if (!ShouldLog() || seen_items.contains(item_id)) {
        return;
    }
    const auto* item = GW::Items::GetItemById(item_id);
    if (!item || item->type == GW::Constants::ItemType::Bundle) {
        return;
    }
    seen_items.insert(item_id);

    const auto distance_to = [&pos](const float x, const float y) { return Distance(x, y, pos.x, pos.y); };
    ChestOpening* opening = nullptr;
    for (auto& candidate : pending_openings) {
        const auto* chest = FindChest(candidate.chest_agent_id);
        if (chest && distance_to(chest->x, chest->y) <= CHEST_LOOT_RADIUS) {
            opening = &candidate;
            break;
        }
    }
    if (!opening) {
        const GW::AgentGadget* best = nullptr;
        auto best_distance = CHEST_LOOT_RADIUS;
        if (const auto* agents = GW::Agents::GetAgentArray()) {
            for (const auto* agent : *agents) {
                const auto* gadget = agent ? agent->GetAsAgentGadget() : nullptr;
                if (!gadget) {
                    continue;
                }
                const bool clicked = gadget->agent_id == interact.agent_id && TIMER_DIFF(interact.at) < INTERACT_TTL_MS;
                if (gadget->extra_type != LOCKED_CHEST_EXTRA_TYPE && !clicked && !known_chests.contains(gadget->agent_id)) {
                    continue;
                }
                if (const auto d = distance_to(gadget->pos.x, gadget->pos.y); d <= best_distance) {
                    best = gadget;
                    best_distance = d;
                }
            }
        }
        if (!best) {
            return;
        }
        known_chests.insert(best->agent_id);
        auto& chest = RegisterChest(*best);
        if (!chest.number) {
            chest.number = ++run.chests_opened;
        }
        ChestOpening created;
        created.id = next_id++;
        created.chest_agent_id = best->agent_id;
        created.lockpicks_before = lockpicks_now;
        created.keys_before = keys_now;
        pending_openings.push_back(std::move(created));
        opening = &pending_openings.back();
    }
    if (!opening->my_click_seen && interact.agent_id == opening->chest_agent_id && TIMER_DIFF(interact.at) < INTERACT_TTL_MS) {
        opening->my_click_seen = true;
        opening->lockpicks_before = interact.lockpicks;
        opening->keys_before = interact.keys;
    }
    opening->last_loot_at = TIMER_INIT();

    auto loot = MakeLoot(item_id, *item, pos);
    const auto loot_id = loot.id;
    const auto enc_name = loot.enc_name;
    const auto enc_info = loot.enc_info;
    opening->loot.push_back(std::move(loot));
    Decode(enc_name, loot_id, DecodeLootName);
    Decode(enc_info, loot_id, DecodeLootInfo);
}

ChestLoot ChestRunLogger::MakeLoot(const uint32_t item_id, const GW::Item& item, const GW::Vec2f& pos)
{
    ChestLoot loot;
    loot.id = next_id++;
    loot.created = TIMER_INIT();
    GetLocalTime(&loot.when);
    loot.x = pos.x;
    loot.y = pos.y;
    loot.item_id = item_id;
    loot.quantity = item.quantity > 0 ? item.quantity : 1;
    loot.value = item.value;
    loot.item_type = static_cast<uint32_t>(item.type);
    if (item.type == GW::Constants::ItemType::Gold_Coin) {
        loot.gold = true;
        loot.name = "Gold";
        loot.quantity = item.value;
        return loot;
    }
    loot.model_id = item.model_id;
    loot.model_file_id = item.model_file_id;
    loot.profession = item.profession;
    loot.interaction = item.interaction;
    loot.item_formula = item.item_formula;
    loot.dye = item.dye;
    if (item.mod_struct && item.mod_struct_size) {
        loot.raw_mods.assign(item.mod_struct, item.mod_struct + item.mod_struct_size);
    }
    if (const auto* req = FindModifier(loot.raw_mods, MOD_REQUIREMENT)) {
        loot.req_value = req->arg2() & 0xf;
        loot.req_attribute = AttributeLabel(req->arg1());
    }
    if (const auto* dmg = FindModifier(loot.raw_mods, MOD_DAMAGE)) {
        loot.damage_min = dmg->arg2() & 0xff;
        loot.damage_max = dmg->arg1() & 0xff;
        if (const auto* dmg_type = FindModifier(loot.raw_mods, MOD_DAMAGE_TYPE)) {
            loot.damage_type = DamageTypeLabel(dmg_type->arg1());
        }
    }
    if (item.name_enc) {
        loot.enc_item_name = item.name_enc;
    }
    if (const wchar_t* enc = item.complete_name_enc && *item.complete_name_enc ? item.complete_name_enc : item.name_enc) {
        loot.enc_name = enc;
    }
    if (item.info_string && *item.info_string) {
        loot.enc_info = item.info_string;
    }
    loot.decodes_left = (loot.enc_name.empty() ? 0 : 1) + (loot.enc_info.empty() ? 0 : 1);
    return loot;
}

std::vector<std::string> ChestRunLogger::LootFields(const ChestLoot& loot)
{
    std::vector<std::string> fields = {loot.name, Num(loot.quantity), Num(loot.value), loot.rarity, Rounded(loot.x), Rounded(loot.y), Num(loot.item_id)};
    if (loot.gold) {
        fields.resize(ITEM_FIELDS);
        return fields;
    }
    char dye_buf[32];
    std::snprintf(dye_buf, sizeof(dye_buf), "%u:%u/%u/%u/%u", loot.dye.dye_tint, static_cast<uint32_t>(loot.dye.dye1),
        static_cast<uint32_t>(loot.dye.dye2), static_cast<uint32_t>(loot.dye.dye3), static_cast<uint32_t>(loot.dye.dye4));
    char interaction_buf[16];
    std::snprintf(interaction_buf, sizeof(interaction_buf), "0x%08X", loot.interaction);
    fields.insert(fields.end(), {Num(loot.model_id), Num(loot.model_file_id), ItemTypeLabel(loot.item_type),
        ProfessionLabel(loot.profession), loot.req_value ? Num(loot.req_value) : "", loot.req_attribute,
        loot.damage_max ? Num(loot.damage_min) : "", loot.damage_max ? Num(loot.damage_max) : "", loot.damage_type,
        (loot.interaction & 0x08000000) ? "1" : "0", dye_buf, interaction_buf, Num(loot.item_formula),
        FormatRawMods(loot.raw_mods)});
    return fields;
}

void ChestRunLogger::TrackGroundDrop(const uint32_t item_id, const GW::Vec2f& pos)
{
    const auto* item = terminating ? nullptr : GW::Items::GetItemById(item_id);
    if (!item || !NeedsIdentifying(*item) || GW::Map::GetInstanceType() != GW::Constants::InstanceType::Explorable) {
        return;
    }
    const auto known = std::ranges::find_if(ground_drops, [&](const GroundDrop& d) {
        return d.state == PickupState::OnGround && d.model_file_id == item->model_file_id && d.x == Rounded(pos.x) && d.y == Rounded(pos.y);
    });
    if (known != ground_drops.end()) {
        known->item_id = item_id;
        return;
    }
    const GW::AgentGadget* chest = nullptr;
    auto chest_distance = CHEST_LOOT_RADIUS;
    if (const auto* agents = GW::Agents::GetAgentArray()) {
        for (const auto* agent : *agents) {
            const auto* gadget = agent ? agent->GetAsAgentGadget() : nullptr;
            if (!gadget) {
                continue;
            }
            const auto distance = Distance(gadget->pos.x, gadget->pos.y, pos.x, pos.y);
            const bool locked = gadget->extra_type == LOCKED_CHEST_EXTRA_TYPE;
            const bool chest_locked = chest && chest->extra_type == LOCKED_CHEST_EXTRA_TYPE;
            if (distance <= CHEST_LOOT_RADIUS && (!chest || (locked && !chest_locked) || (locked == chest_locked && distance < chest_distance))) {
                chest = gadget;
                chest_distance = distance;
            }
        }
    }
    if (!chest) {
        return;
    }
    GroundDrop drop;
    drop.item_id = item_id;
    drop.model_file_id = item->model_file_id;
    drop.map_id = static_cast<uint32_t>(GW::Map::GetMapID());
    drop.x = Rounded(pos.x);
    drop.y = Rounded(pos.y);
    if (item->mod_struct && item->mod_struct_size) {
        drop.raw_mods = FormatRawMods({item->mod_struct, item->mod_struct + item->mod_struct_size});
    }
    const auto me = GW::Agents::GetControlledCharacterId();
    const auto owner = item_owners.find(item_id);
    drop.reserved_for_me = me && owner != item_owners.end() && owner->second == me;
    drop.logged_here = ShouldLog() && seen_items.contains(item_id);
    drop.chest_agent_id = chest->agent_id;
    drop.chest_x = Rounded(chest->pos.x);
    drop.chest_y = Rounded(chest->pos.y);
    drop.loot = MakeLoot(item_id, *item, pos);
    const auto loot_id = drop.loot.id;
    const auto enc_name = drop.loot.enc_name;
    const auto enc_info = drop.loot.enc_info;
    ground_drops.push_back(std::move(drop));
    Decode(enc_name, loot_id, DecodeLootName);
    Decode(enc_info, loot_id, DecodeLootInfo);
}

void ChestRunLogger::CheckPickups()
{
    const auto me = GW::Agents::GetControlledCharacterId();
    for (auto& drop : ground_drops) {
        if (drop.state != PickupState::OnGround || drop.map_id != current_map_id) {
            continue;
        }
        if (drop.file.empty() && map_name_for == current_map_id && !map_name.empty()) {
            drop.file = RunFilePath(current_map_id, WideToUtf8(map_name.c_str()));
        }
        if (!drop.item_id) {
            continue;
        }
        const auto owner = item_owners.find(drop.item_id);
        drop.reserved_for_me |= me && owner != item_owners.end() && owner->second == me;
        const auto* item = GW::Items::GetItemById(drop.item_id);
        if (item && item->bag && item->model_file_id == drop.model_file_id) {
            drop.state = PickupState::PickedUp;
            drop.resolved_at = TIMER_INIT();
        }
    }
}

void ChestRunLogger::LeaveGroundDrops()
{
    std::erase_if(ground_drops, [](const GroundDrop& d) { return d.state == PickupState::OnGround && !d.reserved_for_me; });
    for (auto& drop : ground_drops) {
        if (drop.state == PickupState::OnGround) {
            drop.state = PickupState::LeftBehind;
            drop.resolved_at = TIMER_INIT();
        }
    }
}

void ChestRunLogger::WritePickups()
{
    last_pickups_write = TIMER_INIT();
    std::erase_if(ground_drops, [](const GroundDrop& d) {
        return d.state != PickupState::OnGround && (!d.reserved_for_me || d.file.empty() || TIMER_DIFF(d.resolved_at) >= PICKUP_KEEP_MS);
    });
    const auto me = MyName();
    if (me.empty()) {
        return;
    }
    std::set<std::filesystem::path> files;
    for (const auto& drop : ground_drops) {
        if (drop.state != PickupState::OnGround) {
            files.insert(drop.file);
        }
    }
    for (const auto& path : files) {
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            continue;
        }
        std::set<const GroundDrop*> written;
        std::set<const GroundDrop*> filled;
        uint32_t rows_added = 0;
        const bool saved = EditFileLocked(path, [&](std::string& content) {
            auto lines = SplitLines(content);
            const auto table = ReadCsvHeader(lines, csv_sep);
            const auto c_picked = table.Column("picked_up"), c_opener = table.Column("opened_by"), c_file = table.Column("model_file_id");
            const auto c_x = table.Column("item_x"), c_y = table.Column("item_y"), c_raw = table.Column("raw_mods");
            const auto c_date = table.Column("date"), c_time = table.Column("time"), c_map = table.Column("map_id");
            const auto c_chest = table.Column("chest_agent_id"), c_chest_x = table.Column("chest_x"), c_chest_y = table.Column("chest_y");
            if (std::max({c_picked, c_opener, c_file, c_x, c_y, c_raw, c_date, c_time, c_map, c_chest, c_chest_x, c_chest_y}) == SIZE_MAX) {
                return false;
            }
            const auto seconds_of = [](const std::string& time) {
                int h = 0, m = 0, s = 0;
                return std::sscanf(time.c_str(), "%d:%d:%d", &h, &m, &s) == 3 ? h * 3600 + m * 60 + s : -1;
            };
            for (const auto& drop : ground_drops) {
                if (drop.state == PickupState::OnGround || drop.file != path) {
                    continue;
                }
                bool row_exists = false;
                for (size_t i = lines.size(); i-- > table.first_row;) {
                    if (lines[i].find(me) == std::string::npos || lines[i].find(drop.x) == std::string::npos) {
                        continue;
                    }
                    auto f = SplitCsvLine(lines[i], table.sep);
                    f.resize(std::max(f.size(), table.header.size()));
                    if (f[c_opener] != me || f[c_x] != drop.x || f[c_y] != drop.y || f[c_file] != Num(drop.model_file_id) || f[c_raw] != drop.raw_mods) {
                        continue;
                    }
                    row_exists = true;
                    if (!f[c_picked].empty()) {
                        continue;
                    }
                    f[c_picked] = drop.state == PickupState::PickedUp ? "yes" : "no";
                    lines[i] = JoinCsv(f, table.sep);
                    written.insert(&drop);
                    break;
                }
                if (written.contains(&drop)) {
                    continue;
                }
                if (row_exists) {
                    filled.insert(&drop);
                    continue;
                }
                if (!drop.reserved_for_me || drop.logged_here || !drop.chest_agent_id || drop.loot.decodes_left) {
                    continue;
                }
                const auto drop_date = DateString(drop.loot.when);
                const auto drop_seconds = seconds_of(TimeString(drop.loot.when));
                std::vector<std::string> chest_row;
                bool later_row = false;
                for (size_t i = lines.size(); i-- > table.first_row;) {
                    if (lines[i].find(drop.chest_x) == std::string::npos || !lines[i].starts_with(drop_date)) {
                        continue;
                    }
                    auto f = SplitCsvLine(lines[i], table.sep);
                    f.resize(std::max(f.size(), table.header.size()));
                    const auto row_seconds = seconds_of(f[c_time]);
                    if (f[c_map] != Num(drop.map_id) || f[c_chest] != Num(drop.chest_agent_id) || f[c_chest_x] != drop.chest_x
                        || f[c_chest_y] != drop.chest_y || row_seconds < 0 || std::abs(row_seconds - drop_seconds) > MISSED_ROW_WINDOW_S) {
                        continue;
                    }
                    later_row |= row_seconds >= drop_seconds;
                    if (chest_row.empty()) {
                        chest_row = std::move(f);
                    }
                }
                if (chest_row.empty() || (!later_row && TIMER_DIFF(drop.resolved_at) < MISSED_ROW_WAIT_MS)) {
                    continue;
                }
                std::vector<std::string> row(chest_row.begin(), chest_row.begin() + c_opener);
                row[c_date] = drop_date;
                row[c_time] = TimeString(drop.loot.when);
                row.push_back(me);
                row.resize(row.size() + OPENER_FIELDS - 1);
                auto loot = drop.loot;
                loot.name = loot.name.empty() ? "?" : loot.name;
                loot.rarity = loot.rarity.empty() && !loot.gold ? "White" : loot.rarity;
                std::ranges::move(LootFields(loot), std::back_inserter(row));
                row.resize(std::max(row.size(), table.header.size()));
                row[c_picked] = drop.state == PickupState::PickedUp ? "yes" : "no";
                lines.push_back(JoinCsv(row, table.sep));
                written.insert(&drop);
                ++rows_added;
            }
            if (written.empty()) {
                return false;
            }
            content.clear();
            for (const auto& line : lines) {
                content += line + "\r\n";
            }
            return true;
        });
        if (saved) {
            missed_rows_added += rows_added;
        }
        std::erase_if(ground_drops, [&](const GroundDrop& d) { return filled.contains(&d) || (saved && written.contains(&d)); });
    }
}

void ChestRunLogger::OnItemOwnerChanged(const uint32_t item_id, const uint32_t owner_agent_id)
{
    item_owners[item_id] = owner_agent_id;
}

// GW recycles the id of a picked up item for the next one created; without this that next item is skipped.
void ChestRunLogger::OnItemIdReused(const uint32_t item_id)
{
    seen_items.erase(item_id);
    item_owners.erase(item_id);
    for (auto& drop : ground_drops) {
        if (drop.item_id == item_id) {
            drop.item_id = 0;
        }
    }
    watched_unidentified.erase(item_id);
}

void ChestRunLogger::OnAgentStateChanged(const uint32_t agent_id, const bool dead)
{
    if (agent_id != GW::Agents::GetControlledCharacterId()) {
        return;
    }
    if (dead && !player_dead && ShouldLog()) {
        ++run.deaths;
    }
    player_dead = dead;
}

void ChestRunLogger::OnMapLoaded()
{
    map_changed = true;
}

ChestOpening* ChestRunLogger::FindOpening(const uintptr_t id)
{
    const auto it = std::ranges::find_if(pending_openings, [id](const ChestOpening& o) { return o.id == id; });
    return it == pending_openings.end() ? nullptr : &*it;
}

ChestLoot* ChestRunLogger::FindLoot(const uintptr_t id)
{
    for (auto& opening : pending_openings) {
        for (auto& loot : opening.loot) {
            if (loot.id == id) {
                return &loot;
            }
        }
    }
    for (auto& drop : ground_drops) {
        if (drop.loot.id == id) {
            return &drop.loot;
        }
    }
    return nullptr;
}

void ChestRunLogger::OnStringDecoded(const uintptr_t param, const wchar_t* decoded)
{
    if (outstanding_decodes > 0) {
        --outstanding_decodes;
    }
    const auto slot = static_cast<DecodeSlot>(param & ((1u << DECODE_SLOT_BITS) - 1));
    const auto id = param >> DECODE_SLOT_BITS;
    const auto text = WideToUtf8(decoded);
    switch (slot) {
        case DecodeMapName:
            if (id == map_name_for && decoded) {
                map_name = decoded;
                if (run.active && run.map_id == id && run.map_name.empty()) {
                    run.map_name = map_name;
                }
            }
            return;
        case DecodeGuessName: {
            guess_names[static_cast<uint32_t>(id)] = text;
            for (const auto& guess : pending_guesses) {
                if (guess.destination_id == id) {
                    ApplyGuess(guess.map_id, guess.x, guess.y, text);
                }
            }
            std::erase_if(pending_guesses, [id](const PendingGuess& g) { return g.destination_id == id; });
            return;
        }
        case DecodeChatChest: {
            const auto chest = std::ranges::find_if(chest_messages, [id](const ChestMessage& m) { return m.id == id; });
            if (chest != chest_messages.end()) {
                chest->decoded = StripMarkupToSingleLine(text);
            }
            return;
        }
        case DecodeChestName:
            if (auto* chest = FindChest(static_cast<uint32_t>(id)); chest && chest->name_pending) {
                chest->name = StripMarkupToSingleLine(text);
                chest->name_pending = false;
            }
            return;
        case DecodeLootInfo:
            if (auto* loot = FindLoot(id)) {
                loot->info = StripMarkupToSingleLine(text);
                loot->decodes_left -= loot->decodes_left ? 1 : 0;
            }
            return;
        case DecodeIdentifiedName:
        case DecodeIdentifiedInfo:
            if (auto* identified = FindIdentified(id)) {
                (slot == DecodeIdentifiedName ? identified->name : identified->info) = StripMarkupToSingleLine(text);
                identified->decodes_left -= identified->decodes_left ? 1 : 0;
            }
            return;
        case DecodeLootName:
            break;
    }

    auto* loot = FindLoot(id);
    if (!loot) {
        return;
    }
    loot->decodes_left -= loot->decodes_left ? 1 : 0;
    loot->name = StripMarkupToSingleLine(text);
    constexpr std::string_view prefix = "<c=@";
    if (text.starts_with(prefix)) {
        if (const auto tag_end = text.find('>', prefix.size()); tag_end != std::string::npos) {
            loot->rarity = RarityFromTag(text.substr(prefix.size(), tag_end - prefix.size()));
        }
    }
}

bool ChestRunLogger::OnChatMessage(const wchar_t* message)
{
    if (!message || !message[0] || !message[1]) {
        return false;
    }
    const auto set_favor = [this](const FavorState state, const uint32_t minutes) {
        favor = state;
        favor_minutes = minutes;
        favor_updated_at = TIMER_INIT();
    };
    const bool requested_by_us = favor_requested_at && TIMER_DIFF(favor_requested_at) < FAVOR_REPLY_WINDOW_MS;

    if (message[0] == 0x8102) {
        switch (message[1]) {
            case 0x223F:
                set_favor(FavorState::Active, ExtractEncodedValue(message));
                return requested_by_us;
            case 0x2240:
                set_favor(FavorState::Inactive, 0);
                return requested_by_us;
            case 0x23E2:
            case 0x23E3:
            case 0x23E5:
                set_favor(FavorState::Active, 0);
                return false;
            case 0x23E4:
            case 0x23E6:
                set_favor(FavorState::Inactive, 0);
                return false;
            default:
                return false;
        }
    }
    if (message[0] == 0x8101 && message[1] == 0x7B91) {
        set_favor(FavorState::Active, ExtractEncodedValue(message));
    }
    else if (message[0] == 0x8101 && message[1] == 0x7B92) {
        set_favor(FavorState::Inactive, 0);
    }
    return false;
}

void ChestRunLogger::OnChestMessage(const wchar_t* message)
{
    if (!ShouldLog() || !message || message[0] != MSG_CHEST_REVEALS) {
        return;
    }
    chest_messages.push_back({next_id++, TIMER_INIT(), message, "", ReservedNameFromMessage(message)});
    const auto& stored = chest_messages.back();
    Decode(stored.message, stored.id, DecodeChatChest);
}

void ChestRunLogger::MatchChestMessages()
{
    for (auto chest = chest_messages.begin(); chest != chest_messages.end();) {
        // The item argument is usually not encoded like the item's own name, so the decoded text is compared too.
        ChestLoot* best = nullptr;
        long best_gap = CHEST_MESSAGE_MATCH_MS + 1;
        for (auto& opening : pending_openings) {
            for (auto& loot : opening.loot) {
                const auto gap = std::abs(static_cast<long>(loot.created - chest->time));
                if (loot.gold || loot.linked_to_chat || gap >= best_gap) {
                    continue;
                }
                if ((!loot.enc_item_name.empty() && chest->message.find(loot.enc_item_name) != std::wstring::npos)
                    || (!loot.name.empty() && chest->decoded.find(loot.name) != std::string::npos)) {
                    best = &loot;
                    best_gap = gap;
                }
            }
        }
        if (best) {
            best->linked_to_chat = true;
            best->reserved_for = chest->reserved_for;
            chest = chest_messages.erase(chest);
        }
        else if (TIMER_DIFF(chest->time) > CHEST_MESSAGE_TTL_MS) {
            chest = chest_messages.erase(chest);
        }
        else {
            ++chest;
        }
    }
}

std::vector<std::string> ChestRunLogger::RowPrefix(const SYSTEMTIME& when, const RunChest& chest) const
{
    return {DateString(when), TimeString(when), run.id, Num(run.map_id), WideToUtf8(run.map_name.c_str()), run.hard_mode ? "HM" : "NM",
        Num(party_players), Num(party_heroes), Num(party_henchmen), FavorLabel(favor), chest.number ? Num(chest.number) : "",
        chest.name.empty() ? (chest.locked ? "Locked Chest" : "Chest") : chest.name, Num(chest.agent_id), Rounded(chest.x),
        Rounded(chest.y), Rounded(chest.z)};
}

void ChestRunLogger::FinalizeOpening(ChestOpening& opening)
{
    const auto me = GW::Agents::GetControlledCharacterId();
    bool has_mine = false;
    for (auto& loot : opening.loot) {
        const auto owner_it = item_owners.find(loot.item_id);
        loot.owner = owner_it == item_owners.end() ? 0u : owner_it->second;
        loot.mine = loot.owner != 0 && loot.owner == me;
        has_mine |= loot.mine;
        if (loot.owner) {
            loot.opened_by = PlayerName(loot.owner);
        }
        else {
            loot.opened_by = loot.reserved_for.empty() ? "free" : loot.reserved_for;
        }
        if (loot.name.empty()) {
            loot.name = "?";
        }
        if (loot.rarity.empty() && !loot.gold) {
            loot.rarity = "White";
        }
    }

    auto* chest = FindChest(opening.chest_agent_id);
    if (!chest) {
        return;
    }
    if (has_mine) {
        opening.lockpicks_after = GW::Items::CountItemByModelId(GW::Constants::ItemID::Lockpick);
        opening.keys_after = CountKeys();
        lockpicks_now = opening.lockpicks_after;
        keys_now = opening.keys_after;
        if (opening.lockpicks_after < opening.lockpicks_before) {
            opening.my_opened_with = "lockpick";
            opening.my_lockpick_broke = true;
        }
        else if (opening.keys_after < opening.keys_before) {
            opening.my_opened_with = "key";
        }
        else if (chest->locked && opening.lockpicks_before > 0) {
            opening.my_opened_with = "lockpick";
        }
        else {
            opening.my_opened_with = chest->locked ? "unknown" : "none";
        }
        const bool used_lockpick = opening.my_opened_with == "lockpick";
        run.my_opened_with_lockpick += used_lockpick ? 1 : 0;
        run.my_lockpicks_broken += opening.my_lockpick_broke ? 1 : 0;
        run.my_keys_used += opening.my_opened_with == "key" ? 1 : 0;
        session.my_opened_with_lockpick += used_lockpick ? 1 : 0;
        session.my_lockpicks_broken += opening.my_lockpick_broke ? 1 : 0;
        if (interact.agent_id == opening.chest_agent_id) {
            interact = {};
        }
    }

    for (const auto& loot : opening.loot) {
        const bool new_opener = std::ranges::find(chest->opened_by, loot.opened_by) == chest->opened_by.end();
        if (new_opener) {
            chest->opened_by.push_back(loot.opened_by);
            ++session.chests_opened;
        }
        for (auto* stats : {&run.by_opener[loot.opened_by], &session.by_opener[loot.opened_by]}) {
            stats->chests += new_opener ? 1 : 0;
            if (loot.gold) {
                stats->gold += loot.value;
            }
            else {
                ++stats->items;
                stats->value += loot.value * loot.quantity;
                ++stats->by_rarity[loot.rarity];
            }
        }
    }

    opening.chest_number = chest->number;
    opening.chest_x = chest->x;
    opening.chest_y = chest->y;
    if (run.map_name.empty() && map_name_for == run.map_id) {
        run.map_name = map_name;
    }
    for (const auto& loot : opening.loot) {
        auto fields = RowPrefix(loot.when, *chest);
        if (loot.mine) {
            fields.insert(fields.end(), {loot.opened_by, Num(opening.lockpicks_before), Num(opening.lockpicks_after),
                opening.my_lockpick_broke ? "1" : "0"});
        }
        else {
            fields.push_back(loot.opened_by);
            fields.resize(fields.size() + OPENER_FIELDS - 1);
        }
        std::ranges::move(LootFields(loot), std::back_inserter(fields));
        QueueCsvLine(std::move(fields));
    }

    recent_openings.push_back(std::move(opening));
    if (recent_openings.size() > MAX_RECENT_OPENINGS) {
        recent_openings.pop_front();
    }
}

std::filesystem::path ChestRunLogger::RunFilePath(const uint32_t map_id, const std::string& name)
{
    if (const auto known = run_files.find(map_id); known != run_files.end()) {
        return known->second;
    }
    if (name.empty()) {
        return runs_folder / (L"map_" + std::to_wstring(map_id) + L".csv");
    }
    const auto base = SafeFileName(name);
    auto path = runs_folder / (base + L".csv");
    const auto taken_here = std::ranges::any_of(run_files, [&path, map_id](const auto& known) { return known.first != map_id && known.second == path; });
    const auto owner = FirstMapIdInCsv(path, csv_sep);
    if (taken_here || (owner && owner != map_id)) {
        path = runs_folder / (base + L" (" + std::to_wstring(map_id) + L").csv");
    }
    run_files[map_id] = path;
    return path;
}

void ChestRunLogger::SplitOldCsv()
{
    old_csv_checked = true;
    const auto old_path = csv_folder / L"chestruns.csv";
    const auto kept_path = csv_folder / L"chestruns (before split per map).csv";
    std::error_code ec;
    if (!std::filesystem::exists(old_path, ec)) {
        return;
    }
    std::filesystem::rename(old_path, kept_path, ec);
    if (ec) {
        old_csv_checked = false;
        split_status = "chestruns.csv is open in another program: close it to split it into one file per map.";
        return;
    }
    const auto lines = SplitLines(ReadWholeFile(kept_path));
    const auto old = ReadCsvHeader(lines, csv_sep);
    const auto new_header = SplitCsvLine(csv_header.substr(csv_header.find('\n') + 1), csv_sep);
    std::vector<size_t> source(new_header.size());
    for (size_t i = 0; i < new_header.size(); i++) {
        source[i] = old.Column(new_header[i]);
    }
    const auto col_map = old.Column("map_id"), col_name = old.Column("map_name");
    if (col_map == SIZE_MAX) {
        split_status = "Could not split chestruns.csv: unknown columns. It is kept as \"chestruns (before split per map).csv\".";
        return;
    }
    std::map<std::filesystem::path, std::vector<std::string>> by_file;
    for (size_t i = old.first_row; i < lines.size(); i++) {
        if (lines[i].empty()) {
            continue;
        }
        const auto f = SplitCsvLine(lines[i], old.sep);
        std::vector<std::string> row(new_header.size());
        for (size_t c = 0; c < row.size(); c++) {
            row[c] = source[c] < f.size() ? f[source[c]] : std::string{};
        }
        const auto map_id = col_map < f.size() ? std::strtoul(f[col_map].c_str(), nullptr, 10) : 0;
        const auto name = col_name < f.size() ? f[col_name] : std::string{};
        by_file[RunFilePath(map_id, name)].push_back(JoinCsv(row, csv_sep));
    }
    std::filesystem::create_directories(runs_folder, ec);
    size_t rows = 0;
    for (const auto& [path, rows_of_map] : by_file) {
        if (!AppendCsvLines(path, rows_of_map)) {
            split_status = "Could not write " + WideToUtf8(path.filename().c_str()) + "; the old file is kept as \"chestruns (before split per map).csv\".";
            return;
        }
        rows += rows_of_map.size();
    }
    split_status = "Split chestruns.csv into " + std::to_string(by_file.size()) + " map file(s) (" + std::to_string(rows) + " rows) in the runs folder.";
}

bool ChestRunLogger::AppendCsvLines(const std::filesystem::path& path, const std::vector<std::string>& lines)
{
    if (!checked_headers.contains(path)) {
        bool unknown_layout = false;
        const auto columns = SplitCsvLine(csv_header.substr(csv_header.find('\n') + 1), csv_sep);
        const bool checked = EditFileLocked(path, [this, &unknown_layout, &columns](std::string& content) {
            const auto old_lines = SplitLines(content);
            const auto old = ReadCsvHeader(old_lines, csv_sep);
            if (content.empty() || (old.sep == csv_sep && old.header == columns)) {
                return false;
            }
            unknown_layout = std::ranges::any_of(old.header, [&columns](const std::string& c) { return !std::ranges::contains(columns, c); });
            if (unknown_layout) {
                return false;
            }
            content = csv_header + "\r\n";
            content.insert(content.find('\n'), "\r");
            for (size_t i = old.first_row; i < old_lines.size(); ++i) {
                if (old_lines[i].empty()) {
                    continue;
                }
                const auto fields = SplitCsvLine(old_lines[i], old.sep);
                std::vector<std::string> row(columns.size());
                for (size_t c = 0; c < columns.size(); ++c) {
                    const auto source = old.Column(columns[c]);
                    row[c] = source < fields.size() ? fields[source] : std::string{};
                }
                content += JoinCsv(row, csv_sep) + "\r\n";
            }
            return true;
        });
        if (!checked) {
            return false;
        }
        if (unknown_layout) {
            SYSTEMTIME st;
            GetLocalTime(&st);
            wchar_t suffix[48];
            std::swprintf(suffix, std::size(suffix), L"_old_%04d-%02d-%02d_%02d%02d%02d.csv", st.wYear, st.wMonth, st.wDay,
                st.wHour, st.wMinute, st.wSecond);
            std::error_code ec;
            std::filesystem::rename(path, path.parent_path() / (path.stem().wstring() + suffix), ec);
            if (ec) {
                return false;
            }
        }
        checked_headers.insert(path);
    }

    return EditFileLocked(path, [this, &lines](std::string& content) {
        if (content.empty()) {
            auto header = csv_header;
            header.insert(header.find('\n'), "\r");
            content = header + "\r\n";
        }
        else if (!content.ends_with('\n')) {
            content += "\r\n";
        }
        for (const auto& line : lines) {
            content += line + "\r\n";
        }
        return true;
    });
}

void ChestRunLogger::FlushCsvLines()
{
    last_flush_attempt = TIMER_INIT();
    if (unwritten_lines.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(runs_folder, ec);
    for (auto it = unwritten_lines.begin(); it != unwritten_lines.end();) {
        std::filesystem::create_directories(it->first.parent_path(), ec);
        it = AppendCsvLines(it->first, it->second) ? unwritten_lines.erase(it) : std::next(it);
    }
}

void ChestRunLogger::QueueCsvLine(std::vector<std::string> fields)
{
    const auto name = !run.map_name.empty() ? run.map_name : map_name_for == run.map_id ? map_name : std::wstring{};
    // Excel locks a CSV it has open; keep the line and retry instead of losing it.
    fields.resize(std::max(fields.size(), static_cast<size_t>(std::ranges::count(std::string_view(CSV_HEADER), ';') + 1)));
    unwritten_lines[RunFilePath(run.map_id, WideToUtf8(name.c_str()))].push_back(JoinCsv(fields, csv_sep));
    FlushCsvLines();
}

void ChestRunLogger::WatchInventory()
{
    last_inventory_watch = TIMER_INIT();
    for (const auto bag_id : INVENTORY_BAGS) {
        const auto* bag = GW::Items::GetBag(bag_id);
        if (!bag) {
            continue;
        }
        for (const auto* item : bag->items) {
            if (!item) {
                continue;
            }
            if (!(item->interaction & INTERACTION_IDENTIFIED)) {
                if (NeedsIdentifying(*item)) {
                    watched_unidentified[item->item_id] = item->model_file_id;
                }
                continue;
            }
            const auto watched = watched_unidentified.find(item->item_id);
            if (watched == watched_unidentified.end()) {
                continue;
            }
            const bool same_item = watched->second == item->model_file_id;
            watched_unidentified.erase(watched);
            if (same_item) {
                IdentifiedItem identified;
                identified.id = next_id++;
                identified.item_id = item->item_id;
                identified.found_at = TIMER_INIT();
                identified_items.push_back(std::move(identified));
            }
        }
    }
}

void ChestRunLogger::QueueAlreadyIdentified()
{
    for (const auto bag_id : INVENTORY_BAGS) {
        const auto* bag = GW::Items::GetBag(bag_id);
        if (!bag) {
            continue;
        }
        for (const auto* item : bag->items) {
            if (!item || !(item->interaction & INTERACTION_IDENTIFIED) || (item->interaction & INTERACTION_GREEN)) {
                continue;
            }
            const std::string_view rarity = ItemRarity(*item);
            if (rarity != "Blue" && rarity != "Purple" && rarity != "Gold") {
                continue;
            }
            if (watched_unidentified.contains(item->item_id) || std::ranges::contains(identified_items, item->item_id, &IdentifiedItem::item_id)) {
                continue;
            }
            IdentifiedItem identified;
            identified.id = next_id++;
            identified.item_id = item->item_id;
            identified.found_at = TIMER_INIT();
            identified.catch_up = true;
            identified_items.push_back(std::move(identified));
        }
    }
}

IdentifiedItem* ChestRunLogger::FindIdentified(const uintptr_t id)
{
    const auto it = std::ranges::find(identified_items, id, &IdentifiedItem::id);
    return it == identified_items.end() ? nullptr : &*it;
}

void ChestRunLogger::CaptureIdentified(IdentifiedItem& identified)
{
    identified.captured = true;
    const auto* item = GW::Items::GetItemById(identified.item_id);
    if (!item) {
        return;
    }
    identified.model_id = item->model_id;
    identified.model_file_id = item->model_file_id;
    identified.value = item->value;
    identified.type = ItemTypeLabel(static_cast<uint32_t>(item->type));
    identified.rarity = ItemRarity(*item);
    identified.inscribable = (item->interaction & INTERACTION_INSCRIBABLE) != 0;
    std::vector<GW::ItemModifier> mods;
    if (item->mod_struct && item->mod_struct_size) {
        mods.assign(item->mod_struct, item->mod_struct + item->mod_struct_size);
    }
    identified.raw_mods = FormatRawMods(mods);
    if (const auto* req = FindModifier(mods, MOD_REQUIREMENT)) {
        identified.req_value = Num(req->arg2() & 0xf);
        identified.req_attribute = AttributeLabel(req->arg1());
    }
    if (const auto* dmg = FindModifier(mods, MOD_DAMAGE)) {
        identified.damage_max = Num(dmg->arg1() & 0xff);
    }
    const wchar_t* enc_name = item->single_item_name && *item->single_item_name ? item->single_item_name : item->complete_name_enc;
    if (enc_name && *enc_name) {
        identified.enc_name = enc_name;
    }
    if (item->info_string && *item->info_string) {
        identified.enc_info = item->info_string;
    }
    identified.decodes_left = (identified.enc_name.empty() ? 0 : 1) + (identified.enc_info.empty() ? 0 : 1);
    const auto id = identified.id;
    const auto name = identified.enc_name;
    const auto info = identified.enc_info;
    Decode(name, id, DecodeIdentifiedName);
    Decode(info, id, DecodeIdentifiedInfo);
}

void ChestRunLogger::WriteIdentifiedMods()
{
    last_mods_write = TIMER_INIT();
    const auto ready = [](const IdentifiedItem& i) { return i.captured && i.decodes_left == 0; };
    if (std::ranges::none_of(identified_items, ready)) {
        return;
    }
    std::erase_if(identified_items, [](const IdentifiedItem& i) { return i.captured && !i.model_file_id; });
    const auto me = MyName();
    std::error_code ec;
    if (me.empty() || !std::filesystem::exists(runs_folder, ec)) {
        return;
    }

    struct RunFile {
        std::filesystem::path path;
        std::vector<std::string> lines;
        CsvTable table;
    };
    std::vector<RunFile> files;
    for (const auto& entry : std::filesystem::directory_iterator(runs_folder, ec)) {
        const auto stem = entry.path().stem().wstring();
        if (entry.path().extension() != L".csv" || stem.find(L"_old_") != std::wstring::npos || stem.find(L"_unsaved_") != std::wstring::npos) {
            continue;
        }
        if (!std::ifstream(entry.path()).is_open()) {
            return;
        }
        RunFile file{entry.path(), SplitLines(ReadWholeFile(entry.path()))};
        file.table = ReadCsvHeader(file.lines, csv_sep);
        if (file.table.Column("identified_name") != SIZE_MAX) {
            files.push_back(std::move(file));
        }
    }

    struct Fill {
        size_t line = 0;
        std::string original;
        std::string updated;
        uintptr_t item = 0;
    };
    std::map<size_t, std::vector<Fill>> fills_by_file;
    std::set<std::pair<size_t, size_t>> claimed;
    std::vector<uintptr_t> unmatched;
    for (const auto& identified : identified_items) {
        if (!ready(identified)) {
            continue;
        }
        const auto identified_mods = SplitRawMods(identified.raw_mods);
        struct Best {
            size_t file = SIZE_MAX;
            size_t line = 0;
            int score = -1;
            std::string when;
        } best;
        bool already_logged = false;
        for (size_t fi = 0; fi < files.size() && !already_logged; fi++) {
            const auto& lines = files[fi].lines;
            const auto& t = files[fi].table;
            const auto col = [&t](const char* name) { return t.Column(name); };
            const auto c_opener = col("opened_by"), c_done = col("identified_name"), c_model = col("model_id"), c_file = col("model_file_id");
            const auto c_type = col("item_type"), c_rarity = col("rarity"), c_req = col("req_value"), c_attr = col("req_attribute");
            const auto c_dmg = col("damage_max"), c_raw = col("raw_mods"), c_date = col("date"), c_time = col("time");
            const auto c_done_raw = col("identified_raw_mods"), c_picked = col("picked_up");
            const auto needed = std::max({c_opener, c_model, c_file, c_rarity});
            if (needed == SIZE_MAX) {
                continue;
            }
            for (size_t li = t.first_row; li < lines.size(); li++) {
                if (claimed.contains({fi, li}) || lines[li].find(me) == std::string::npos) {
                    continue;
                }
                const auto f = SplitCsvLine(lines[li], t.sep);
                const auto at = [&f](const size_t c) { return c < f.size() ? f[c] : std::string{}; };
                if (identified.catch_up && f.size() > needed && f[c_opener] == me && at(c_done) == identified.name
                    && at(c_done_raw) == identified.raw_mods) {
                    already_logged = true;
                    break;
                }
                if (f.size() <= needed || f[c_opener] != me || !at(c_done).empty() || at(c_picked) == "no" || f[c_model] != Num(identified.model_id)
                    || f[c_file] != Num(identified.model_file_id) || f[c_rarity] != identified.rarity || at(c_type) != identified.type) {
                    continue;
                }
                if (!at(c_req).empty() && (at(c_req) != identified.req_value || at(c_attr) != identified.req_attribute)) {
                    continue;
                }
                if (!at(c_dmg).empty() && !identified.damage_max.empty() && at(c_dmg) != identified.damage_max) {
                    continue;
                }
                const auto drop_mods = SplitRawMods(at(c_raw));
                const bool mods_kept = std::ranges::all_of(drop_mods, [&identified_mods](const std::string& m) { return identified_mods.contains(m); });
                if (drop_mods.empty() || !mods_kept) {
                    continue;
                }
                // Newest first: the bags hold the latest drops, older rows are mostly items sold or salvaged unidentified.
                const int score = at(c_picked) == "yes" ? 1 : 0;
                const auto when = at(c_date) + " " + at(c_time);
                if (score > best.score || (score == best.score && when >= best.when)) {
                    best = {fi, li, score, when};
                }
            }
        }
        if (already_logged || best.file == SIZE_MAX) {
            unmatched.push_back(identified.id);
            continue;
        }
        claimed.insert({best.file, best.line});
        const auto& file = files[best.file];
        auto f = SplitCsvLine(file.lines[best.line], file.table.sep);
        f.resize(std::max(f.size(), file.table.header.size()));
        const auto set = [&f, &file](const char* name, const std::string& value) {
            if (const auto c = file.table.Column(name); c != SIZE_MAX) {
                f[c] = value;
            }
        };
        set("identified_name", identified.name.empty() ? "?" : identified.name);
        set("identified_mods", identified.info);
        set("identified_raw_mods", identified.raw_mods);
        set("inscribable", identified.inscribable ? "1" : "0");
        fills_by_file[best.file].push_back({best.line, file.lines[best.line], JoinCsv(f, file.table.sep), identified.id});
    }

    std::set<uintptr_t> written;
    for (const auto& [fi, fills] : fills_by_file) {
        std::vector<uintptr_t> applied;
        const bool saved = EditFileLocked(files[fi].path, [&fills, &applied](std::string& content) {
            auto lines = SplitLines(content);
            for (const auto& fill : fills) {
                if (fill.line < lines.size() && lines[fill.line] == fill.original) {
                    lines[fill.line] = fill.updated;
                    applied.push_back(fill.item);
                }
            }
            if (applied.empty()) {
                return false;
            }
            content.clear();
            for (const auto& line : lines) {
                content += line + "\r\n";
            }
            return true;
        });
        if (saved) {
            written.insert(applied.begin(), applied.end());
        }
    }
    mods_logged += static_cast<uint32_t>(written.size());
    mods_caught_up += static_cast<uint32_t>(std::ranges::count_if(identified_items, [&written](const IdentifiedItem& i) {
        return i.catch_up && written.contains(i.id);
    }));
    std::erase_if(identified_items, [&written](const IdentifiedItem& i) { return written.contains(i.id); });
    // A drop's row is written a few seconds after it lands, so an item identified right away may not have one yet.
    std::erase_if(identified_items, [this, &unmatched](const IdentifiedItem& i) {
        const bool is_unmatched = std::ranges::find(unmatched, i.id) != unmatched.end();
        if (i.catch_up) {
            return is_unmatched;
        }
        if (!is_unmatched || TIMER_DIFF(i.found_at) < UNMATCHED_KEEP_MS) {
            return false;
        }
        ++mods_not_from_chest;
        return true;
    });
}

void ChestRunLogger::StopIdentifyAll(const std::string& why)
{
    id_all.active = false;
    id_all.item_id = 0;
    uint32_t left = 0;
    for (const auto bag_id : INVENTORY_BAGS) {
        if (const auto* bag = GW::Items::GetBag(bag_id)) {
            for (const auto* item : bag->items) {
                left += item && NeedsIdentifying(*item) ? 1 : 0;
            }
        }
    }
    id_status = why + ": " + std::to_string(id_all.identified) + " identified";
    if (left) {
        id_status += ", " + std::to_string(left) + " still unidentified";
    }
    if (!id_all.failed.empty()) {
        id_status += " (" + std::to_string(id_all.failed.size()) + " could not be identified)";
    }
}

void ChestRunLogger::ContinueIdentifyAll()
{
    if (!map_loaded) {
        StopIdentifyAll("Stopped by a map change");
        return;
    }
    if (id_all.item_id) {
        const auto* item = GW::Items::GetItemById(id_all.item_id);
        if (item && (item->interaction & INTERACTION_IDENTIFIED)) {
            ++id_all.identified;
        }
        else if (item && TIMER_DIFF(id_all.sent_at) < IDENTIFY_TIMEOUT_MS) {
            return;
        }
        else {
            id_all.failed.insert(id_all.item_id);
        }
        id_all.item_id = 0;
        id_all.done_at = TIMER_INIT();
    }
    if (TIMER_DIFF(id_all.done_at) < IDENTIFY_PACE_MS) {
        return;
    }

    const GW::Item* next = nullptr;
    const GW::Item* kit = nullptr;
    const auto better_kit = [&kit](const GW::Item* candidate) {
        if (!kit) {
            return true;
        }
        const bool superior = candidate->model_id == GW::Constants::ItemID::IdentificationKit_Superior;
        const bool kit_superior = kit->model_id == GW::Constants::ItemID::IdentificationKit_Superior;
        return superior != kit_superior ? superior : KitUses(*candidate) < KitUses(*kit);
    };
    for (const auto bag_id : INVENTORY_BAGS) {
        const auto* bag = GW::Items::GetBag(bag_id);
        if (!bag) {
            continue;
        }
        for (const auto* item : bag->items) {
            if (!item) {
                continue;
            }
            if (!next && NeedsIdentifying(*item) && !id_all.failed.contains(item->item_id)) {
                next = item;
            }
            if (IsIdentificationKit(*item) && KitUses(*item) && better_kit(item)) {
                kit = item;
            }
        }
    }
    if (!next) {
        StopIdentifyAll("Done");
        return;
    }
    if (!kit) {
        StopIdentifyAll("Out of identification kits");
        return;
    }
    watched_unidentified[next->item_id] = next->model_file_id;
    id_all.item_id = next->item_id;
    id_all.sent_at = TIMER_INIT();
    if (!GW::Items::IdentifyItem(kit->item_id, next->item_id)) {
        id_all.failed.insert(next->item_id);
        id_all.item_id = 0;
        id_all.done_at = TIMER_INIT();
    }
    id_status = "Identifying... " + std::to_string(id_all.identified) + " done";
}

void ChestRunLogger::Update(float)
{
    if (terminating) {
        return;
    }
    in_explorable = GW::Map::GetInstanceType() == GW::Constants::InstanceType::Explorable;
    map_loaded = GW::Map::GetIsMapLoaded();
    current_map_id = static_cast<uint32_t>(GW::Map::GetMapID());
    hard_mode = GW::PartyMgr::GetIsPartyInHardMode();
    party_players = GW::PartyMgr::GetPartyPlayerCount();
    party_heroes = GW::PartyMgr::GetPartyHeroCount();
    party_henchmen = GW::PartyMgr::GetPartyHenchmanCount();

    if (map_changed) {
        map_changed = false;
        left_through = {};
        if (portals_for_map && portals_in_explorable && have_player_pos && !player_dead) {
            if (const auto* portal = NearestPortal(player_x, player_y, LEAVE_PORTAL_RANGE)) {
                left_through = {portals_for_map, *portal};
            }
        }
        previous_map_id = portals_for_map;
        previous_map_name = map_name_for == portals_for_map && !map_name.empty() ? WideToUtf8(map_name.c_str()) : std::string{};
        portals.clear();
        portals_for_map = 0;
        arrival_checked = false;
        EndRun();
        LeaveGroundDrops();
        seen_items.clear();
        item_owners.clear();
        chest_messages.clear();
        known_chests.clear();
        interact = {};
        have_player_pos = false;
        player_dead = false;
        fresh_map = true;
    }

    if (current_map_id != map_name_for && map_loaded) {
        map_name_for = current_map_id;
        map_name.clear();
        wchar_t enc[8] = {};
        const auto* info = GW::Map::GetMapInfo(static_cast<GW::Constants::MapID>(current_map_id));
        if (info && GW::UI::UInt32ToEncStr(info->name_id, enc, std::size(enc))) {
            map_name_enc = enc;
            Decode(map_name_enc, map_name_for, DecodeMapName);
        }
    }

    if (const auto* me = map_loaded ? GW::Agents::GetControlledCharacter() : nullptr) {
        const auto step = have_player_pos ? Distance(me->pos.x, me->pos.y, player_x, player_y) : 0.f;
        if (run.active && step < MAX_STEP_DISTANCE) {
            run.distance += step;
        }
        player_x = me->pos.x;
        player_y = me->pos.y;
        have_player_pos = true;
    }

    if (map_loaded && portals_for_map != current_map_id) {
        ReadPortals();
    }
    if (left_through.map_id && map_name_for == current_map_id && !map_name.empty()) {
        if (left_through.map_id != current_map_id) {
            RecordExit(left_through.map_id, left_through.portal, WideToUtf8(map_name.c_str()));
        }
        left_through = {};
    }
    if (!arrival_checked && have_player_pos && portals_for_map == current_map_id) {
        arrival_checked = true;
        if (in_explorable && previous_map_id && previous_map_id != current_map_id) {
            if (const auto* portal = NearestPortal(player_x, player_y, ARRIVE_PORTAL_RANGE)) {
                RecordExit(current_map_id, *portal, previous_map_name);
            }
            else {
                // Some town portals are not portal props, so the spawn point stands in for them.
                RecordExit(current_map_id, {player_x, player_y}, previous_map_name, SPAWN_ENTRANCE_RANGE);
            }
        }
    }

    if (run.active && !run.shape_checked && map_name_for == current_map_id && !map_name.empty()) {
        run.shape_checked = true;
        ExportMapShape(false);
    }

    if (run.active && (!logging_active || (map_loaded && !in_explorable))) {
        EndRun();
    }
    if (in_explorable && map_loaded && !logging_active) {
        fresh_map = false;
    }
    if (!run.active && logging_active && in_explorable && map_loaded && have_player_pos) {
        StartRun(!fresh_map);
        fresh_map = false;
    }

    if (run.active && TIMER_DIFF(last_inventory_count) >= INVENTORY_COUNT_MS) {
        last_inventory_count = TIMER_INIT();
        lockpicks_now = GW::Items::CountItemByModelId(GW::Constants::ItemID::Lockpick);
        keys_now = CountKeys();
    }
    if (run.active && TIMER_DIFF(last_spawn_scan) >= SPAWN_SCAN_MS) {
        ScanChestSpawns();
    }

    const bool favor_stale = !favor_updated_at || TIMER_DIFF(favor_updated_at) >= FAVOR_STALE_MS;
    const bool favor_request_in_flight = favor_requested_at && TIMER_DIFF(favor_requested_at) < FAVOR_STALE_MS;
    if (logging_active && map_loaded && favor_stale && !favor_request_in_flight) {
        favor_requested_at = TIMER_INIT();
        GW::Chat::SendChat('/', L"favor");
    }

    if (!unwritten_lines.empty() && TIMER_DIFF(last_flush_attempt) >= CSV_RETRY_MS) {
        FlushCsvLines();
    }

    MatchChestMessages();

    if (!old_csv_checked && !csv_folder.empty()) {
        SplitOldCsv();
    }
    if (map_loaded && TIMER_DIFF(last_inventory_watch) >= INVENTORY_WATCH_MS) {
        WatchInventory();
    }
    if (map_loaded && in_explorable && !map_changed) {
        CheckPickups();
    }
    if (TIMER_DIFF(last_pickups_write) >= MODS_WRITE_MS
        && std::ranges::any_of(ground_drops, [](const GroundDrop& d) { return d.state != PickupState::OnGround; })) {
        WritePickups();
    }
    for (auto& identified : identified_items) {
        if (!identified.captured && TIMER_DIFF(identified.found_at) >= IDENTIFIED_SETTLE_MS) {
            CaptureIdentified(identified);
        }
    }
    if (!identified_items.empty() && TIMER_DIFF(last_mods_write) >= MODS_WRITE_MS) {
        WriteIdentifiedMods();
    }
    if (id_all.active) {
        ContinueIdentifyAll();
    }

    for (auto it = pending_openings.begin(); it != pending_openings.end();) {
        const auto quiet_for = TIMER_DIFF(it->last_loot_at);
        const auto* chest = FindChest(it->chest_agent_id);
        const bool decoded = (!chest || !chest->name_pending)
                             && std::ranges::all_of(it->loot, [](const ChestLoot& l) { return l.decodes_left == 0; });
        if ((decoded && quiet_for >= FINALIZE_MIN_MS) || quiet_for >= FINALIZE_MAX_MS) {
            auto opening = std::move(*it);
            it = pending_openings.erase(it);
            FinalizeOpening(opening);
        }
        else {
            ++it;
        }
    }
}

void ChestRunLogger::Draw(IDirect3DDevice9*)
{
    if (!ImGui::Begin(Name(), GetVisiblePtr(), GetWinFlags())) {
        ImGui::End();
        return;
    }

    ImGui::Checkbox("Logging active", &logging_active);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Only for this game client, never saved: starts unchecked every launch.\n"
                          "Tick it on ONE account: it records the chest loot of the whole party in range.");
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset session")) {
        session = SessionStats{};
        session.start = TIMER_INIT();
        recent_openings.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("Open log folder")) {
        std::error_code ec;
        std::filesystem::create_directories(csv_folder, ec);
        ShellExecuteW(nullptr, L"open", csv_folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    ImGui::SameLine();
    if (ImGui::Button("Export map shape")) {
        ExportMapShape(true);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Saves the walkable area of the current map to maps\\<map name>.json, for drawing chest spots on the real map.\n"
                          "Done automatically at the start of each run if the file is missing.");
    }

    const auto chosen_map = spawn_map_selected ? spawn_map_selected : current_map_id;
    const auto chosen = std::ranges::find_if(exported_maps, [chosen_map](const auto& m) { return m.map_id == chosen_map; });
    const auto chosen_label = chosen != exported_maps.end() ? chosen->name
                              : map_name_for == chosen_map && !map_name.empty() ? WideToUtf8(map_name.c_str())
                                                                                 : "Map " + std::to_string(chosen_map);
    ImGui::SetNextItemWidth(220.f);
    if (ImGui::BeginCombo("##spawnmap", chosen_label.c_str())) {
        RefreshExportedMaps();
        for (const auto& [id, name, path] : exported_maps) {
            if (ImGui::Selectable(name.c_str(), id == chosen_map)) {
                spawn_map_selected = id;
            }
        }
        if (exported_maps.empty()) {
            ImGui::TextDisabled("No map shapes saved yet");
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Make spawn map")) {
        MakeSpawnMap(chosen_map);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Draws the chest spots of the chosen map from runs\\<map name>.csv on its real outline, with the chance of a chest per run,\n"
                          "and opens it in your browser (maps\\<map name>.html). Press it again after more runs to update it.\n"
                          "Exits are named once you have walked through them with this plugin loaded, or by hand under Exit names.");
    }
    if (!spawn_map_status.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", spawn_map_status.c_str());
    }
    DrawExitNames(chosen_map);

    if (id_all.active) {
        if (ImGui::Button("Stop identifying")) {
            StopIdentifyAll("Stopped");
        }
    }
    else if (ImGui::Button("Identify & log")) {
        QueueAlreadyIdentified();
        id_all = {};
        id_all.active = true;
        id_status = "Identifying...";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Identifies every unidentified item in your bags (not storage), superior kits first.\n"
                          "The mods of items that came out of a logged chest go into that drop's row in runs\\<map name>.csv.\n"
                          "Works on every account: load this plugin there too, no need to tick Logging active.\n"
                          "Items you identify yourself while the plugin is loaded are logged the same way.\n"
                          "Items already identified without the plugin are caught up too, when every mod seen at the drop is still on them.");
    }
    ImGui::SameLine();
    ImGui::Text("Mods logged: %u", mods_logged);
    if (mods_caught_up) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%u already identified, caught up)", mods_caught_up);
    }
    if (mods_not_from_chest) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%u identified item(s) not from a logged chest)", mods_not_from_chest);
    }
    if (!identified_items.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("- %zu waiting", identified_items.size());
    }
    if (!id_status.empty()) {
        ImGui::TextDisabled("%s", id_status.c_str());
    }
    if (missed_rows_added) {
        ImGui::TextDisabled("%u chest drop(s) of this account added: the logging account had missed them.", missed_rows_added);
    }
    if (!split_status.empty()) {
        ImGui::TextDisabled("%s", split_status.c_str());
    }

    switch (favor) {
        case FavorState::Active:
            ImGui::TextColored(ImVec4(0.4f, 1.f, 0.4f, 1.f), favor_minutes ? "Favor of the Gods: active (%u min left)" : "Favor of the Gods: active",
                favor_minutes);
            break;
        case FavorState::Inactive:
            ImGui::TextColored(ImVec4(1.f, 0.5f, 0.4f, 1.f), "Favor of the Gods: none");
            break;
        case FavorState::Unknown:
            ImGui::TextDisabled("Favor of the Gods: unknown yet");
            break;
    }
    if (logging_active && !run.active) {
        ImGui::SameLine();
        ImGui::TextDisabled("- waiting for an explorable area...");
    }
    for (const auto& [path, lines] : unwritten_lines) {
        ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f),
            "%zu line(s) waiting: %s is open in another program (Excel?). They are saved as soon as it is closed.",
            lines.size(), WideToUtf8(path.filename().c_str()).c_str());
    }

    const auto opener_table = [](const char* id, const std::map<std::string, OpenerStats>& by_opener) {
        if (by_opener.empty() || !ImGui::BeginTable(id, 4 + static_cast<int>(std::size(RARITY_ORDER)), ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
            return;
        }
        ImGui::TableSetupColumn("Opened by", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Chests", ImGuiTableColumnFlags_WidthFixed, 50.0f);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 55.0f);
        ImGui::TableSetupColumn("Gold", ImGuiTableColumnFlags_WidthFixed, 45.0f);
        for (const auto* rarity : RARITY_ORDER) {
            ImGui::TableSetupColumn(rarity, ImGuiTableColumnFlags_WidthFixed, 45.0f);
        }
        ImGui::TableHeadersRow();
        for (const auto& [opener, stats] : by_opener) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(opener.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%u", stats.chests);
            ImGui::TableNextColumn();
            ImGui::Text("%u", stats.value);
            ImGui::TableNextColumn();
            ImGui::Text("%u", stats.gold);
            for (const auto* rarity : RARITY_ORDER) {
                ImGui::TableNextColumn();
                const auto it = stats.by_rarity.find(rarity);
                ImGui::TextColored(RarityColor(rarity), "%u", it == stats.by_rarity.end() ? 0u : it->second);
            }
        }
        ImGui::EndTable();
    };

    ImGui::Separator();
    if (run.active) {
        const auto map_label = WideToUtf8((run.map_name.empty() ? map_name : run.map_name).c_str());
        const auto locked_seen = std::ranges::count_if(run.chests, [](const RunChest& c) { return c.locked; });
        ImGui::Text("Run: %s %s - %s%s - %u chest(s) opened / %lld locked seen - walked %.0f - %u death(s)", map_label.c_str(),
            run.hard_mode ? "HM" : "NM", DurationString(static_cast<double>(TIMER_DIFF(run.start)) / 1000.0).c_str(),
            run.partial ? " (started mid-map)" : "", run.chests_opened, static_cast<long long>(locked_seen), run.distance, run.deaths);
        ImGui::Text("This account: %u lockpick(s) (started with %u), %u broken, %u%% retention, %u key(s) used", lockpicks_now,
            run.lockpicks_start, run.my_lockpicks_broken, RetentionPct(run.my_opened_with_lockpick, run.my_lockpicks_broken),
            run.my_keys_used);
        opener_table("run_openers", run.by_opener);
    }
    else {
        ImGui::TextDisabled("No run in progress.");
    }

    ImGui::Separator();
    const auto hours = session.run_seconds / 3600.0;
    ImGui::Text("Session: %u run(s), %s in runs - %u chest opening(s) by the party, %u locked chest(s) seen - this account %u%% lockpick retention",
        session.runs, DurationString(session.run_seconds).c_str(), session.chests_opened, session.chests_seen,
        RetentionPct(session.my_opened_with_lockpick, session.my_lockpicks_broken));
    if (hours > 0.01) {
        ImGui::SameLine();
        ImGui::Text("- %.0f openings/hour", session.chests_opened / hours);
    }
    if (ImGui::CollapsingHeader("Session by player")) {
        opener_table("session_openers", session.by_opener);
    }

    if (run.active && ImGui::CollapsingHeader("Chests on this map", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginTable("run_chests", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 30.0f);
            ImGui::TableSetupColumn("X", ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn("Y", ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn("Distance", ImGuiTableColumnFlags_WidthFixed, 60.0f);
            ImGui::TableSetupColumn("Opened by", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();
            for (const auto& chest : run.chests) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (chest.number) {
                    ImGui::Text("%u", chest.number);
                }
                ImGui::TableNextColumn();
                ImGui::Text("%.0f", chest.x);
                ImGui::TableNextColumn();
                ImGui::Text("%.0f", chest.y);
                ImGui::TableNextColumn();
                ImGui::Text("%.0f", Distance(chest.x, chest.y, player_x, player_y));
                ImGui::TableNextColumn();
                if (chest.opened_by.empty()) {
                    ImGui::TextColored(ImVec4(1.f, 0.85f, 0.3f, 1.f), "not opened (seen at %s)", DurationString(chest.first_seen_seconds).c_str());
                }
                else {
                    std::string openers;
                    for (const auto& name : chest.opened_by) {
                        openers += (openers.empty() ? "" : ", ") + name;
                    }
                    ImGui::TextUnformatted(openers.c_str());
                }
            }
            ImGui::EndTable();
        }
    }

    if (ImGui::BeginTable("chest_loot", 7, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, -1))) {
        ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 60.0f);
        ImGui::TableSetupColumn("Chest", ImGuiTableColumnFlags_WidthFixed, 40.0f);
        ImGui::TableSetupColumn("Position", ImGuiTableColumnFlags_WidthFixed, 100.0f);
        ImGui::TableSetupColumn("Opened by", ImGuiTableColumnFlags_WidthFixed, 130.0f);
        ImGui::TableSetupColumn("Item", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 50.0f);
        ImGui::TableSetupColumn("Lockpick", ImGuiTableColumnFlags_WidthFixed, 70.0f);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();

        for (auto it = recent_openings.rbegin(); it != recent_openings.rend(); ++it) {
            const auto& opening = *it;
            for (const auto& loot : opening.loot) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%02d:%02d:%02d", loot.when.wHour, loot.when.wMinute, loot.when.wSecond);
                ImGui::TableNextColumn();
                ImGui::Text("%u", opening.chest_number);
                ImGui::TableNextColumn();
                ImGui::Text("%.0f, %.0f", opening.chest_x, opening.chest_y);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(loot.opened_by.c_str());
                ImGui::TableNextColumn();
                if (loot.gold) {
                    ImGui::Text("%u gold", loot.value);
                }
                else {
                    ImGui::TextColored(RarityColor(loot.rarity), "%s", loot.name.c_str());
                    if (ImGui::IsItemHovered() && !loot.info.empty()) {
                        ImGui::SetTooltip("%s", loot.info.c_str());
                    }
                }
                ImGui::TableNextColumn();
                ImGui::Text("%u", loot.gold ? loot.value : loot.value * loot.quantity);
                ImGui::TableNextColumn();
                if (!loot.mine) {
                    ImGui::TextDisabled("-");
                }
                else if (opening.my_lockpick_broke) {
                    ImGui::TextColored(ImVec4(1.f, 0.5f, 0.4f, 1.f), "broke");
                }
                else {
                    ImGui::TextUnformatted(opening.my_opened_with == "lockpick" ? "kept" : opening.my_opened_with.c_str());
                }
            }
        }
        ImGui::EndTable();
    }

    ImGui::End();
}
