#pragma once

#include <optional>
#include <vector>
#include "ECS.h"

optional<vector<Entity*>> find_route(Entity* origin, Entity* destination);
bool has_arrived(const Entity& ship, Vector2d destination);
bool issue_move(Entity& ship, Vector2d goal, bool append);
bool issue_attack(Entity& ship, Entity& target, bool append);

inline constexpr double min_system_spacing = 2.5 * meters_per_au;
inline constexpr double max_lane_length = 10 * meters_per_au;

EntityTemplate make_faustus_template();
void spawn_spacecraft_grid(Vector2d position, int spawn_num);
void SpawnEntities();
string name_system(bool unique);
void create_jump_lane(Entity* origin, Entity* destination);
SystemPlacement place_system();
void spawn_systems();
void spawn_celestial_bodies();

ImFont* load_ui_font(ImFontAtlas& atlas, const fs::path& font, float pixels);
void Initialize_game();
Entity* resolve_menu_target();
bool issue_menu_move(Entity& ship, bool append);
void Draw_Frame();

void Process_Mouse_Buttons();
void Process_Keyboard_Input();
void update_camera_and_pointer();
void Refresh_Input(nanoseconds elapsed);
