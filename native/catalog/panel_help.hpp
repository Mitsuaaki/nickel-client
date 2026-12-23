// Short explanations and section labels shown by the module settings panel.
#pragma once
#include "setting_access.hpp"
#include <string_view>
#include <algorithm>

namespace overlay::panel {
struct Hint { std::string_view module; const char* text; };
inline constexpr Hint hints[] = {
    {"auto_clicker", "To click while you hold a key, set the key above to Hold mode and turn off Hold below."},
    {"right_clicker", "If an item is on both lists, the blocklist wins."},
    {"no_slow_down", "All covers item use. Blocks has a separate switch."},
    {"view_model", "Copy transfers the three offsets to the other hand. Reset affects this hand only."},
    {"teams", "Review automatic colors, name prefixes and the list of teammates when a player is misclassified."},
    {"path_finder", "In a respawning mine, use Visible Only. Turn off Fast Mine to check inventory gains and nearby drops."},
    {"quick_totem", "Press once in the inventory. Check the offhand if the item does not stay equipped."},
    {"inventory_manager", "Review the drop rules below before enabling. Dropped items leave your inventory."},
    {"auto_refill", "Refills empty slots. Replenish handles stacks that are still partly full."},
    {"replenish", "Tops up low stacks. Use Auto Refill to fill empty slots."},
    {"chest_filler", "Chest Stealer has priority if both are enabled."},
    {"chest_stealer", "While active, this pauses Chest Filler to avoid moving items back and forth."},
    {"auto_eat", "This module takes priority over the meal setting in Path Finder."},
    {"criticals", "The server may reject Packet mode. Jump also changes your movement."},
    {"fast_bow", "Draw speed changes the local animation. The server decides the power of the shot."},
    {"crystal_optimizer", "Local display only. A server update can bring the crystal back."},
    {"anchor_optimizer", "Local display only. A server update can bring the anchor back."},
    {"anti_crystal", "Damage reduction depends on the rules of the world."},
    {"misplace", "A stationary target may have no new position to display."},
    {"piercing", "An obstacle can still prevent an interaction on the server."},
    {"no_fall", "Fall damage depends on the world. Check the result before relying on it."},
    {"velocity", "100% keeps the normal knockback. Lower the multipliers to take less."},
    {"speed", "0.1 is the normal walking speed. Raise it to move faster."},
    {"jesus", "Movement on water depends on the rules of the world."},
    {"phase", "The world can correct your position near solid blocks."},
    {"look_tp", "The world can refuse a blocked or unreachable destination."},
    {"anti_immobile", "Some movement locks are part of a world transition."},
    {"no_server_rotation", "View changes may be necessary after joining a world or using a portal."},
    {"anti_debuff", "Hiding an effect locally does not guarantee its removal in the world."},
    {"fast_eat", "The world can enforce its own eating delay."},
    {"faster_inventory", "Falls back to the standard inventory when the current menu requires it."},
    {"time_changer", "Only the displayed time changes. World events keep their original schedule."},
    {"seed_ore_esp", "Loaded blocks are observations. Reference markers depend on an available seed."},
    {"player_locator", "Only shows positions supplied by the world. Missing data can leave this empty."},
    {"reach_range", "Cancel Attacks also changes your controls. Leave it off for display only."},
    {"damage_indicators", "A ~ marks an estimate when health is predicted."},
    {"target_hud", "A ~ marks an estimate when health is predicted."},
    {"nametags", "A ~ marks an estimate when health is predicted."},
    {"spammer", "Signed chat may prevent sending. Check that the server permits automated messages."},
    {"stream_hide", "With DX12, captures do not show what Nickel draws. Icons and outlines drawn by the game stay visible. Blur effects pause while it is on."},
    {"pack_switcher", "Changes global packs. World and server packs keep their own selection."},
    {"insta_break", "A local break can be reversed if the world rejects it."},
    {"world_seed", "A seed may be unavailable. Copying it replaces the contents of the clipboard."},
    {"visual_range", "Covers players who come into view. Player Log covers the whole server."},
    {"player_log", "Covers the player list of the whole server. Visual Range covers players who come into view."},
    {"no_packet", "Blocking communication can interrupt your session. Turn this off to resume."},
    {"packet_logger", "Select one direction or leave both switches off to see both directions."},
    {"nickel_users", "Only consenting sessions on this PC and the same server are visible."},
    {"subtitles", "When enabled, LRCLIB receives the song title, artist and available album and duration."},
    {"air_place", "The preview is indicative. The world can refuse the placement."},
    {"server_ip", "Check the custom text before sharing your screen. The address can be visible on the HUD."},
    {"optimizations", "Limits distant entities by type. Lower distances can make them appear abruptly."},
    {"base_finder", "Markers are estimates based on nearby signs of activity."},
    {"health_warning", "Turn off Pulse for a steady warning and a numeric health indicator."},
    {"auto_disconnect", "Crossing the threshold may end the session. Review the mode and command first."},
    {"regen", "Uncover may affect nearby blocks. Keep it off in protected mines."},
    {"pvp_bot", "Movement and view can also be controlled by other modules. Pause them if controls conflict."},
    {"skin_stealer", "Saves a local copy. Ask the creator before reusing a skin."},
    {"walls", "Use Outline ESP for contours or Chams for colored fills."},
};
struct Section { std::string_view module, field; const char* label; };
inline constexpr Section sections[] = {
    {"path_finder", "allow_break", "Travel"},
    {"path_finder", "max_fall", "Fall protection"},
    {"path_finder", "throwaway_blocks", "Materials"},
    {"path_finder", "rotations", "Steering"},
    {"path_finder", "search_time", "Route search"},
    {"path_finder", "mine_blocks", "Mining"},
    {"path_finder", "junk_items", "Inventory"},
    {"path_finder", "wander_radius", "Exploration"},
    {"path_finder", "path_hud", "On screen"},
    {"aim_assist", "mode", "Target selection"},
    {"aim_assist", "horizontal_speed", "Steering"},
    {"aim_assist", "multi_point", "Aim points"},
    {"aim_assist", "hold_click", "Activation"},
    {"pvp_bot", "mode", "Target selection"},
    {"pvp_bot", "chase", "Travel"},
    {"pvp_bot", "cps", "Actions"},
    {"pvp_bot", "heal_threshold", "Healing"},
    {"pvp_bot", "side_pearl", "Pearls"},
    {"elytra_fly", "mode", "Flight controls"},
    {"elytra_fly", "boost_acceleration", "Acceleration"},
    {"elytra_fly", "firework", "Fireworks"},
    {"elytra_fly", "auto_takeoff", "Takeoff"},
    {"hand_chams", "fill", "Fill"},
    {"hand_chams", "outline", "Outline"},
    {"hand_chams", "main_hand", "Hands"},
    {"view_model", "main_hand_x", "Main hand"},
    {"view_model", "offhand_x", "Offhand"},
    {"no_render", "fire_overlay", "First person"},
    {"no_render", "fog", "Fog"},
    {"no_render", "weather", "Weather"},
    {"no_render", "mobs", "Entities"},
    {"base_finder", "signals", "Detection"},
    {"base_finder", "labels", "Markers"},
    {"base_finder", "chunk_ages", "Chunk age"},
    {"base_finder", "trails", "Trails"},
    {"minimap", "size", "Map"},
    {"minimap", "show_players", "Players"},
    {"minimap", "show_hostile_mobs", "Creatures"},
    {"minimap", "show_finds", "Markers"},
    {"seed_ore_esp", "range", "Scan"},
    {"seed_ore_esp", "diamond", "Ores"},
    {"module_list", "alignment", "Layout"},
    {"module_list", "glow", "Appearance"},
    {"module_list", "show_extra_info", "Details"},
    {"module_list", "gradient", "Colors"},
    {"custom_crosshair", "shape", "Shape"},
    {"custom_crosshair", "color", "Appearance"},
    {"custom_crosshair", "dynamic_gap", "Movement"},
    {"custom_crosshair", "target_highlight", "Target"},
    {"sound_esp", "footsteps", "Sound types"},
    {"sound_esp", "players_only", "Filters"},
    {"sound_esp", "range", "Markers"},
    {"inventory_manager", "mode", "Behavior"},
    {"inventory_manager", "preferred_sword_slot", "Preferred slots"},
    {"inventory_manager", "droppable_items", "Dropping items"},
    {"right_clicker", "delay", "Timing"},
    {"right_clicker", "blocks_only", "Filters"},
    {"auto_mlg", "trigger", "Fall protection"},
    {"auto_mlg", "water_bucket", "Materials"},
    {"auto_mlg", "silent", "Steering"},
    {"teams", "auto_color", "Team colors"},
    {"teams", "name_prefix", "Names"},
};
inline const char* Help(std::string_view module) {
    for (auto& hint : hints) if (hint.module == module) return hint.text;
    return nullptr;
}
inline const char* Heading(std::string_view module, std::string_view field) {
    for (auto& section : sections) if (section.module == module && field == section.field) return section.label;
    return nullptr;
}
// Copy the three offsets to the opposite hand or restore just the selected hand.
template<class OnChange>
void EditHand(Module& item, const Module& stock, bool mainHand, bool copy, OnChange changed) {
    if (item.id != "view_model" || stock.id != item.id) return;
    const std::string source = mainHand ? "main_hand_" : "offhand_";
    const std::string target = !copy ? source : (mainHand ? "offhand_" : "main_hand_");
    for (auto& field : item.settings) {
        if (field.kind != "number" || field.id.find(target) != 0) continue;
        const auto key = source + field.id.substr(target.size());
        const auto* from = Find(copy ? item : stock, key.c_str());
        if (!from) continue;
        const double value = std::clamp(from->number, field.minimum, field.maximum);
        if (value == field.number) continue;
        field.number = value;
        changed(field);
    }
}
}
