#pragma once

#include <ToolboxUIPlugin.h>

#include <Windows.h>

#include <cstdint>
#include <ctime>
#include <deque>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <GWCA/GameContainers/GamePos.h>
#include <GWCA/GameEntities/Agent.h>
#include <GWCA/GameEntities/Item.h>

enum class FavorState : uint8_t {
    Unknown,
    Active,
    Inactive,
};

struct ChestLoot {
    uintptr_t id = 0;
    clock_t created = 0;
    SYSTEMTIME when = {};
    bool gold = false;
    float x = 0.f;
    float y = 0.f;

    std::wstring enc_name;
    std::wstring enc_info;
    std::wstring enc_item_name;
    std::string name;
    std::string info;
    std::string rarity;
    uint32_t decodes_left = 0;

    uint32_t quantity = 1;
    uint32_t value = 0;
    uint32_t owner = 0;
    bool mine = false;
    std::string opened_by;
    std::string reserved_for;
    bool linked_to_chat = false;

    uint32_t item_id = 0;
    uint32_t model_id = 0;
    uint32_t model_file_id = 0;
    uint32_t item_type = 0;
    uint32_t profession = 0;
    uint32_t interaction = 0;
    uint32_t item_formula = 0;
    GW::DyeInfo dye = {};
    uint32_t req_value = 0;
    std::string req_attribute;
    uint32_t damage_min = 0;
    uint32_t damage_max = 0;
    std::string damage_type;
    std::vector<GW::ItemModifier> raw_mods;
};

struct RunChest {
    uint32_t agent_id = 0;
    bool locked = false;
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    double first_seen_seconds = 0;
    std::wstring enc_name;
    std::string name;
    bool name_pending = false;

    uint32_t number = 0;
    std::vector<std::string> opened_by;
};

// One burst of loot at one chest; party members opening the same chest seconds apart share a burst.
struct ChestOpening {
    uintptr_t id = 0;
    uint32_t chest_agent_id = 0;
    uint32_t chest_number = 0;
    float chest_x = 0.f;
    float chest_y = 0.f;
    clock_t last_loot_at = 0;
    std::vector<ChestLoot> loot;

    bool my_click_seen = false;
    uint32_t lockpicks_before = 0;
    uint32_t keys_before = 0;
    uint32_t lockpicks_after = 0;
    uint32_t keys_after = 0;
    std::string my_opened_with;
    bool my_lockpick_broke = false;
};

struct IdentifiedItem {
    uintptr_t id = 0;
    uint32_t item_id = 0;
    clock_t found_at = 0;
    bool captured = false;
    bool catch_up = false;
    uint32_t decodes_left = 0;

    uint32_t model_id = 0;
    uint32_t model_file_id = 0;
    uint32_t value = 0;
    std::string type;
    std::string rarity;
    std::string req_value;
    std::string req_attribute;
    std::string damage_max;
    bool inscribable = false;
    std::string raw_mods;
    std::wstring enc_name;
    std::wstring enc_info;
    std::string name;
    std::string info;
};

enum class PickupState : uint8_t {
    OnGround,
    PickedUp,
    LeftBehind,
};

struct GroundDrop {
    uint32_t item_id = 0;
    uint32_t model_file_id = 0;
    uint32_t map_id = 0;
    std::string x;
    std::string y;
    std::string raw_mods;
    std::filesystem::path file;
    bool reserved_for_me = false;
    bool logged_here = false;
    uint32_t chest_agent_id = 0;
    std::string chest_x;
    std::string chest_y;
    ChestLoot loot;
    PickupState state = PickupState::OnGround;
    clock_t resolved_at = 0;
};

struct OpenerStats {
    uint32_t chests = 0;
    uint32_t items = 0;
    uint32_t value = 0;
    uint32_t gold = 0;
    std::map<std::string, uint32_t> by_rarity;
};

struct ChestRun {
    bool active = false;
    bool partial = false;
    std::string id;
    SYSTEMTIME started = {};
    clock_t start = 0;
    uint32_t map_id = 0;
    std::wstring map_name;
    bool shape_checked = false;
    bool hard_mode = false;

    float distance = 0.f;
    uint32_t deaths = 0;
    uint32_t chests_opened = 0;
    uint32_t my_opened_with_lockpick = 0;
    uint32_t my_lockpicks_broken = 0;
    uint32_t my_keys_used = 0;
    uint32_t lockpicks_start = 0;
    std::vector<RunChest> chests;
    std::map<std::string, OpenerStats> by_opener;
};

class ChestRunLogger : public ToolboxUIPlugin {
public:
    ChestRunLogger() = default;
    ~ChestRunLogger() override = default;

    const char* Name() const override { return "Chest Run Logger"; }

    void Initialize(ImGuiContext* ctx, ImGuiAllocFns allocator_fns, HMODULE toolbox_dll) override;
    void SignalTerminate() override;
    bool CanTerminate() override;
    void LoadSettings(const wchar_t* folder) override;
    void SaveSettings(const wchar_t* folder) override;
    void Update(float delta) override;
    void Draw(IDirect3DDevice9* device) override;

    void OnGadgetInteract(uint32_t agent_id);
    void OnItemDropped(uint32_t item_id, const GW::Vec2f& pos);
    void TrackGroundDrop(uint32_t item_id, const GW::Vec2f& pos);
    void OnItemOwnerChanged(uint32_t item_id, uint32_t owner_agent_id);
    void OnItemIdReused(uint32_t item_id);
    void OnAgentStateChanged(uint32_t agent_id, bool dead);
    void OnMapLoaded();
    void OnStringDecoded(uintptr_t param, const wchar_t* decoded);
    bool OnChatMessage(const wchar_t* message);
    void OnChestMessage(const wchar_t* message);

private:
    bool ShouldLog() const { return run.active && !terminating && !map_changed; }
    void StartRun(bool partial);
    void ExportMapShape(bool overwrite);
    void ReadPortals();
    void GuessExits();
    void ApplyGuess(uint32_t map_id, int x, int y, const std::string& destination);
    const GW::Vec2f* NearestPortal(float x, float y, float max_distance) const;
    void LoadExits();
    void ParseExits(const std::string& content);
    bool ChangeExits(const std::function<bool()>& change);
    void RenameExit(uint32_t map_id, int x, int y, std::string name);
    void DrawExitNames(uint32_t map_id);
    void RecordExit(uint32_t map_id, const GW::Vec2f& portal, const std::string& destination, int same_range = 300);
    void RefreshExportedMaps();
    void MakeSpawnMap(uint32_t map_id);
    using SkinKey = std::pair<std::string, std::string>;
    std::map<SkinKey, std::string> UpdateSkinNames(const std::set<SkinKey>& seen) const;
    void EndRun();
    void ScanChestSpawns();
    RunChest& RegisterChest(const GW::AgentGadget& gadget);
    RunChest* FindChest(uint32_t agent_id);
    ChestOpening* FindOpening(uintptr_t id);
    ChestLoot* FindLoot(uintptr_t id);
    void MatchChestMessages();
    void FinalizeOpening(ChestOpening& opening);
    ChestLoot MakeLoot(uint32_t item_id, const GW::Item& item, const GW::Vec2f& pos);
    static std::vector<std::string> LootFields(const ChestLoot& loot);
    void Decode(const std::wstring& enc, uintptr_t id, uintptr_t slot);
    uint32_t CountKeys() const;
    std::string PlayerName(uint32_t agent_id) const;

    std::string MyName() const;

    std::vector<std::string> RowPrefix(const SYSTEMTIME& when, const RunChest& chest) const;
    void QueueCsvLine(std::vector<std::string> fields);
    bool AppendCsvLines(const std::filesystem::path& path, const std::vector<std::string>& lines);
    void FlushCsvLines();
    std::filesystem::path RunFilePath(uint32_t map_id, const std::string& name);
    void SplitOldCsv();

    void CheckPickups();
    void LeaveGroundDrops();
    void WritePickups();
    void WatchInventory();
    void QueueAlreadyIdentified();
    void CaptureIdentified(IdentifiedItem& identified);
    IdentifiedItem* FindIdentified(uintptr_t id);
    void WriteIdentifiedMods();
    void ContinueIdentifyAll();
    void StopIdentifyAll(const std::string& why);

    std::filesystem::path csv_folder;
    std::filesystem::path runs_folder;
    std::set<std::filesystem::path> checked_headers;
    std::map<uint32_t, std::filesystem::path> run_files;
    char csv_sep = ',';
    std::string csv_header;
    std::map<std::filesystem::path, std::vector<std::string>> unwritten_lines;
    clock_t last_flush_attempt = 0;
    bool old_csv_checked = false;
    std::string split_status;

    std::unordered_map<uint32_t, uint32_t> watched_unidentified;
    std::deque<IdentifiedItem> identified_items;
    std::deque<GroundDrop> ground_drops;
    clock_t last_pickups_write = 0;
    clock_t last_inventory_watch = 0;
    clock_t last_mods_write = 0;
    uint32_t mods_logged = 0;
    uint32_t mods_caught_up = 0;
    uint32_t mods_not_from_chest = 0;
    uint32_t missed_rows_added = 0;

    struct IdentifyAll {
        bool active = false;
        uint32_t item_id = 0;
        clock_t sent_at = 0;
        clock_t done_at = 0;
        uint32_t identified = 0;
        std::unordered_set<uint32_t> failed;
    } id_all;
    std::string id_status;

    bool logging_active = false;

    bool in_explorable = false;
    bool map_loaded = false;
    uint32_t current_map_id = 0;
    bool hard_mode = false;
    uint32_t party_players = 0;
    uint32_t party_heroes = 0;
    uint32_t party_henchmen = 0;
    uintptr_t map_name_for = 0;
    std::wstring map_name;
    std::wstring map_name_enc;
    bool map_changed = false;
    bool fresh_map = false;
    bool player_dead = false;
    bool have_player_pos = false;
    float player_x = 0.f;
    float player_y = 0.f;
    uint32_t lockpicks_now = 0;
    uint32_t keys_now = 0;
    clock_t last_inventory_count = 0;
    clock_t last_spawn_scan = 0;

    FavorState favor = FavorState::Unknown;
    uint32_t favor_minutes = 0;
    clock_t favor_updated_at = 0;
    clock_t favor_requested_at = 0;

    bool terminating = false;
    clock_t terminate_requested_at = 0;
    uint32_t outstanding_decodes = 0;
    uintptr_t next_id = 1;

    struct ChestInteract {
        uint32_t agent_id = 0;
        clock_t at = 0;
        uint32_t lockpicks = 0;
        uint32_t keys = 0;
    } interact;

    struct MapExit {
        uint32_t map_id = 0;
        int x = 0;
        int y = 0;
        std::string destination;
        std::string guess;
        bool typed = false;
    };
    struct ExitEdit {
        bool active = false;
        uint32_t map_id = 0;
        int x = 0;
        int y = 0;
        std::string name;
    } exit_edit;
    std::string exit_status;
    clock_t last_exits_load = 0;
    std::vector<MapExit> exits;
    uint32_t listed_portals_for = 0;
    std::vector<std::pair<int, int>> listed_portals;
    struct PendingGuess {
        uint32_t map_id = 0;
        int x = 0;
        int y = 0;
        uint32_t destination_id = 0;
    };
    std::vector<PendingGuess> pending_guesses;
    std::map<uint32_t, std::string> guess_names;
    std::vector<GW::Vec2f> portals;
    uint32_t portals_for_map = 0;
    bool portals_in_explorable = false;
    struct LeftThroughPortal {
        uint32_t map_id = 0;
        GW::Vec2f portal;
    } left_through;
    uint32_t previous_map_id = 0;
    std::string previous_map_name;
    bool arrival_checked = true;

    struct ExportedMap {
        uint32_t map_id = 0;
        std::string name;
        std::filesystem::path path;
    };
    std::vector<ExportedMap> exported_maps;
    uint32_t spawn_map_selected = 0;
    std::string spawn_map_status;

    ChestRun run;
    std::deque<ChestOpening> pending_openings;
    std::deque<ChestOpening> recent_openings;
    std::unordered_set<uint32_t> known_chests;

    struct ChestMessage {
        uintptr_t id = 0;
        clock_t time = 0;
        std::wstring message;
        std::string decoded;
        std::string reserved_for;
    };
    std::deque<ChestMessage> chest_messages;

    std::unordered_set<uint32_t> seen_items;
    std::unordered_map<uint32_t, uint32_t> item_owners;

    struct SessionStats {
        clock_t start = 0;
        uint32_t runs = 0;
        double run_seconds = 0;
        uint32_t chests_seen = 0;
        uint32_t chests_opened = 0;
        uint32_t my_opened_with_lockpick = 0;
        uint32_t my_lockpicks_broken = 0;
        std::map<std::string, OpenerStats> by_opener;
    } session;
};
