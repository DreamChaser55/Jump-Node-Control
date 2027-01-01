#include "Functions.h"

fs::path installed_ui_font()
{
	wchar_t directory[MAX_PATH];
	const UINT length = GetWindowsDirectoryW(directory, MAX_PATH);
	if (!length || length >= MAX_PATH) return {};
	return fs::path(directory) / "Fonts" / "arial.ttf";
}

ImFont* load_ui_font(ImFontAtlas& atlas, const fs::path& font, float pixels)
{
	// ImGui asserts on a missing file in debug builds. An installed font is optional.
	if (!font.empty() && ifstream(font, std::ios::binary))
		if (auto* loaded = atlas.AddFontFromFileTTF(path_text(font).c_str(), pixels)) return loaded;

	ImFontConfig fallback;
	fallback.SizePixels = pixels;
	return atlas.AddFontDefault(&fallback);
}

void Initialize_game()
{
	std::cout << NEWL + "Initialize_game()" + NEWL;

	if (!IMGUI_CHECKVERSION() || !ImGui::CreateContext())
		throw std::runtime_error("ImGui context initialization failed");
	imgui_win32_ready = ImGui_ImplWin32_Init(hwnd);
	if (!imgui_win32_ready) throw std::runtime_error("ImGui Win32 initialization failed");
	imgui_dx11_ready = ImGui_ImplDX11_Init(D3D11_Device.Get(), D3D11_Device_Context.Get());
	if (!imgui_dx11_ready) throw std::runtime_error("ImGui Direct3D initialization failed");

	auto& io = ImGui::GetIO();
	io.IniFilename = NULL;
	io.MouseDrawCursor = true;

	if (!load_ui_font(*io.Fonts, installed_ui_font(), std::max(13.f, float(screen_resolution.y) * 0.0156f)))
		throw std::runtime_error("Unable to initialize the UI font");
	if (!ImGui_ImplDX11_CreateDeviceObjects())
		throw std::runtime_error("ImGui device object creation failed");

	LoadResources();

	Stopwatch_FPS_limit.restart();
	Second.restart();

	camera.refresh();

	background_sprite = Sprite{Shader_Lighting_Mode::no_lighting, Color(1.0f, 1.0f, 1.0f, 1.0f), Draw_Layer::Background_and_Universe, name_texture_atlas_subrect_map.at("background_milkyway_4K"), Blend_Mode::Opaque,
		camera.position, 0.0, camera.view_size_world};

	entityTemplateMap["GTSC Faustus"] = make_faustus_template();
	SpawnEntities();

	camera.position = Systems[0]->c_drawable_ptr->sprite.getPosition() + Vector2d(system_radius / 5, system_radius / 5);
	camera.target_position = camera.position;
}

// Route markers follow execution order, with children before their parent.
template<class Visitor>
void visit_route(const Order& order, const Visitor& visit)
{
	for (const auto& leg : order.Suborders) visit_route(leg, visit);
	visit(order);
}

Entity* resolve_menu_target()
{
	if (!Context_Menu::open || !Context_Menu::entity_clicked_on) return nullptr;

	Entity* target = Context_Menu::entity_clicked_on->resolve();
	if (!target)
	{
		// A stale entity menu must never become an empty-space move command.
		Context_Menu::open = false;
		Context_Menu::entity_clicked_on.reset();
	}
	return target;
}

bool issue_menu_move(Entity& ship, bool append)
{
	if (!Context_Menu::open || Context_Menu::entity_clicked_on) return false;
	return issue_move(ship, Context_Menu::world_position, append);
}

void DrawGUI()
{
	Entity* menu_target = resolve_menu_target();
	jump_node_lines.Enqueue();

	// The opaque background fills the viewport, so Render can skip clearing the back buffer.
	background_sprite.setPosition(camera.position);
	background_sprite.setScaling(camera.view_size_world);
	background_sprite.Enqueue();

	if (debug)
	{
		ImGui::SetNextWindowPos({0.0f, 0.0f});

		ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize);

		ImGui::TextUnformatted(("FPS: " + format("{:.2f}", average_fps) + " Frame time: " + format("{:.2f}", double(average_frame_time.count()) / 1000000.0)).c_str());
		ImGui::TextUnformatted(("Cam coords: " + format("{:.3f}", camera.position.x / 1000.0) + " | " +
					 format("{:.3f}", camera.position.y / 1000.0) + " km" + NEWL).c_str());
		ImGui::TextUnformatted(("Cam size.x: " + format("{:.3f}", camera.relative_rectangle.size.x / 1000.0) + " | " +
					 format("{:.3f}", camera.relative_rectangle.size.y / 1000.0)).c_str());
		ImGui::TextUnformatted(("Cam zoom: " + format("{:.3f}", camera.get_zoom())).c_str());

		ImGui::TextUnformatted(("Screen mouse pos in pixels: " + format("{:.3f}", mouse.screen_position_in_pixels.x) +
					 " | " + format("{:.3f}", mouse.screen_position_in_pixels.y)).c_str());
		ImGui::TextUnformatted(("Screen mouse pos ImGui: " + format("{:.3f}", mouse.screen_position_for_imgui.x) +
					 " | " + format("{:.3f}", mouse.screen_position_for_imgui.y)).c_str());
		ImGui::TextUnformatted(("Mouse pos world: " + format("{:.3f}", mouse.world_position.x) +
					 " | " + format("{:.3f}", mouse.world_position.y)).c_str());

		ImGui::TextUnformatted(("Particles: " + to_string(Systems[0]->c_star_system_ptr->Particles.size())).c_str());
		ImGui::Text("Lights: %d (%d over budget)", number_of_active_lights, dropped_lights);

		ImGui::End();
	}

	if (Context_Menu::open)
	{
		Vector2f context_menu_imgui_pixel_position = ScreenPixelToImguiCoords(Context_Menu::screen_px_position);

		ImGui::SetNextWindowPos({context_menu_imgui_pixel_position.x,
								 context_menu_imgui_pixel_position.y});
		const float width = float(screen_resolution.x) * 0.07f;
		ImGui::SetNextWindowSize({width, width * 2.0f});
		ImGui::Begin("Context_Menu", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
					 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
		ImGui::End();
	}

	if (selection.selected_entities_ptrs.empty() == false)
	{
		float sidebar_size_x = float(screen_resolution.x) * 0.2f;
		ImGui::SetNextWindowPos({float(screen_resolution.x) - sidebar_size_x, 0.0f});
		ImGui::SetNextWindowSize({sidebar_size_x, float(screen_resolution.y)});
		ImGui::Begin("Sidebar", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
		ImGui::End();

		if (selection.selected_entities_ptrs.size() == 1)
		{
			Entity* selected_entity_ptr = *selection.selected_entities_ptrs.begin();
			selected_entity_ptr->c_selectable_ptr->Draw_Sidebar_Info();

			if (Context_Menu::open)
			{
				if (selected_entity_ptr->c_spacecraft_ptr && selected_entity_ptr->c_spacecraft_ptr->operational())
				{
					if (menu_target)
					{
						ImGui::Begin("Context_Menu");
						ImGui::TextUnformatted(menu_target->c_selectable_ptr->name.c_str());
						ImGui::End();

						if (selected_entity_ptr->c_weapons_ptr && combat_target(selected_entity_ptr, menu_target->get_reference()))
						{
							ImGui::Begin("Context_Menu");
							if (ImGui::Button("Attack") && issue_attack(*selected_entity_ptr, *menu_target, keyboard.Key_LSHIFT.pressed_down))
								Context_Menu::open = false;
							ImGui::End();
						}
					}
					else
					{
						const auto context_world_position = Context_Menu::world_position;
						string context_menu_string = format("Empty space:\n{:.1f}\n{:.1f}",
															context_world_position.x,
															context_world_position.y);

						ImGui::Begin("Context_Menu");
						ImGui::TextUnformatted(context_menu_string.c_str());
						ImGui::End();

						if (selected_entity_ptr->c_engines_ptr or selected_entity_ptr->c_jump_drive_ptr)
						{
							ImGui::Begin("Context_Menu");
							if (ImGui::Button("Move Here"))
							{
								issue_menu_move(*selected_entity_ptr, keyboard.Key_LSHIFT.pressed_down);
								Context_Menu::open = false;
							}
							ImGui::End();
						}
					}
				}
			}
		}
		else
		{
			ImGui::Begin("Sidebar");
			ImGui::TextUnformatted((to_string(selection.selected_entities_ptrs.size()) + " SELECTED").c_str());
			ImGui::End();
		}

		for (Entity* entity_ptr : selection.selected_entities_ptrs)
		{
			entity_ptr->c_selectable_ptr->Draw_Selection_Brackets();

			if (entity_ptr->c_spacecraft_ptr != nullptr)
			{
				vector<Vector2d> linestrip_vertices;
				linestrip_vertices.emplace_back(entity_ptr->c_drawable_ptr->sprite.getPosition());

				vector<Color> linestrip_vertices_colors;
				linestrip_vertices_colors.emplace_back(Colors::White);

				class Destination_marker_drawer
				{
				public:
					vector<Vector2d>* vertices_ptr;
					vector<Color>* vertices_colors_ptr;

					void operator()(const Order& order) const
					{
						switch (order.type())
						{
							case Order_Type::move:
							{
								auto& move_data = get<order_data::move>(order.data);
								Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, {0.2f, 0.2f, 0.2f, 1.0f}, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"), Blend_Mode::Alpha,
								move_data.destination, 0.0, {35.0, 35.0}}.Enqueue();

								vertices_ptr->emplace_back(move_data.destination);
								vertices_colors_ptr->emplace_back(Color{0.2f, 0.2f, 0.2f, 1.0f});
							}
							break;

							case Order_Type::move_sublight:
							{
								auto& move_sublight_data = get<order_data::move_sublight>(order.data);
								Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, {0.1f, 1.0f, 0.1f, 1.0f}, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"), Blend_Mode::Alpha,
								move_sublight_data.destination, 0.0, {35.0, 35.0}}.Enqueue();

								vertices_ptr->emplace_back(move_sublight_data.destination);
								vertices_colors_ptr->emplace_back(Color{0.1f, 1.0f, 0.1f, 1.0f});
							}
							break;

							case Order_Type::jump_intrasystem:
							{
								auto& jump_intrasystem_data = get<order_data::jump_intrasystem>(order.data);
								Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, {0.1f, 0.1f, 1.0f, 1.0f}, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"), Blend_Mode::Alpha,
								jump_intrasystem_data.destination, 0.0, {35.0, 35.0}}.Enqueue();

								vertices_ptr->emplace_back(jump_intrasystem_data.destination);
								vertices_colors_ptr->emplace_back(Color{0.1f, 0.1f, 1.0f, 1.0f});
							}
							break;

							case Order_Type::jump_intersystem:
							{
								auto& jump_intersystem_data = get<order_data::jump_intersystem>(order.data);
								if (!jump_intersystem_data.destination_system) break;
								Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, {0.1f, 1.0f, 1.0f, 1.0f}, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"), Blend_Mode::Alpha,
								jump_intersystem_data.destination_system->c_drawable_ptr->sprite.getPosition(), 0.0, {system_radius/5.0, system_radius / 5.0}}.Enqueue();

								vertices_ptr->emplace_back(jump_intersystem_data.destination_system->c_drawable_ptr->sprite.getPosition());
								vertices_colors_ptr->emplace_back(Color{0.1f, 1.0f, 1.0f, 1.0f});
							}
							break;

							case Order_Type::attack:
							{
								auto position = get<order_data::attack>(order.data).target_position();
								if (!position) break;
								Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, Colors::Red, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"), Blend_Mode::Alpha,
								*position, 0.0, {40.0, 40.0}}.Enqueue();

								vertices_ptr->emplace_back(*position);
								vertices_colors_ptr->emplace_back(Colors::Red);
							}
							break;
						}
					}
				};

				for (const Order& order : entity_ptr->c_spacecraft_ptr->orders())
				{
					visit_route(order, Destination_marker_drawer{&linestrip_vertices, &linestrip_vertices_colors});
				}

				Linelist{Draw_Layer::GUI_Lower, Blend_Mode::Additive, linestrip_to_linelist(linestrip_vertices), linestrip_to_linelist(linestrip_vertices_colors)}.Enqueue();

				if (entity_ptr->c_jump_drive_ptr != nullptr)
				{
					Linelist{Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Additive,
						visible_circle_vertices(entity_ptr->c_drawable_ptr->sprite.getPosition(), entity_ptr->c_jump_drive_ptr->min_range)}.Enqueue();

					Linelist{Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Additive,
						visible_circle_vertices(entity_ptr->c_drawable_ptr->sprite.getPosition(), entity_ptr->c_jump_drive_ptr->max_range)}.Enqueue();
				}
			}
		}
	}
}

void Draw_Frame()
{
	enqueue_scene();
	pixel_shader_constants.number_of_active_lights.x = number_of_active_lights;
	DrawGUI();

	if (show_demo_window) ImGui::ShowDemoWindow(&show_demo_window);
}
