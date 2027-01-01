#include "Functions.h"

#include <algorithm>
#include <cmath>

static Entity* pick_entity(Vector2d point, Mouse_Button button)
{
	Entity* best = nullptr;
	int best_priority = -1;
	double nearest = 0;
	for (Entity& entity : Entity::Colony)
	{
		auto drawable = entity.c_drawable_ptr;
		if (!drawable || !entity.c_collidable_ptr) continue;
		if (button == Mouse_Button::Right ? !entity.c_spacecraft_ptr : !entity.c_selectable_ptr) continue;
		if (button == Mouse_Button::Wheel && entity.c_star_system_ptr) continue;

		// Picking precedes draw submission. Refresh the icon for this frame's zoom.
		drawable->update_visual_state();
		if (drawable->active_sprite == Active_Sprite::None) continue;
		const auto offset = point - drawable->sprite.getPosition();
		if (drawable->active_sprite == Active_Sprite::Icon && drawable->icon)
		{
			const auto size = drawable->icon->sprite.getScaling();
			if (!DoubleRect{-size / 2., size}.contains_point(offset)) continue;
		}
		else if (!entity.c_collidable_ptr->point_collides(point)) continue;

		// Prefer a ship to its background system, then the nearest overlapping icon.
		const int priority = entity.c_spacecraft_ptr ? 2 : entity.c_star_system_ptr ? 0 : 1;
		const auto distance = offset.get_squared_length();
		if (priority > best_priority || (priority == best_priority && distance < nearest))
		{
			best = &entity;
			best_priority = priority;
			nearest = distance;
		}
	}
	return best;
}

void Process_Mouse_Buttons()
{
	auto& imgui_io = ImGui::GetIO();
	if (imgui_io.WantCaptureMouse)
	{
		mouse.drag_origin.reset();
		return;
	}

	if (mouse.Left_Button.key_event == Key_Event::Pressed)
	{
		Context_Menu::open = false;
		mouse.drag_origin = mouse.world_position;
		mouse.drag_start_normalized = mouse.screen_position_normalized;
	}
	else if (mouse.Left_Button.key_event == Key_Event::Released && mouse.drag_origin)
	{
		// The release may be the first event at the far corner, even for a fast drag.
		const DoubleRect selection_rectangle{*mouse.drag_origin, mouse.world_position - *mouse.drag_origin};
		mouse.drag_origin.reset();
		if ((mouse.drag_start_normalized - mouse.screen_position_normalized).get_length() > 0.05f)
		{
			vector<Entity*> in_rect;
			for (Entity& entity : Entity::Colony)
			{
				if (entity.c_selectable_ptr && selection_rectangle.contains_point(entity.c_drawable_ptr->sprite.getPosition()))
					in_rect.emplace_back(&entity);
			}
			const bool extend = keyboard.Key_LSHIFT.pressed_down;
			if (!extend) selection.clear();
			if (extend && std::all_of(in_rect.begin(), in_rect.end(), [](Entity* ship) { return selection.is_selected(ship); }))
				selection.deselect(in_rect);
			else
				selection.select(in_rect);
		}
		else if (auto hit = pick_entity(mouse.world_position, Mouse_Button::Left))
		{
			if (!keyboard.Key_LSHIFT.pressed_down) selection.clear();
			if (selection.is_selected(hit)) selection.deselect(hit);
			else selection.select(hit);
		}
	}

	if (mouse.Right_Button.key_event == Key_Event::Pressed) Context_Menu::open = false;
	if (mouse.Right_Button.key_event == Key_Event::Released)
	{
		auto target = pick_entity(mouse.world_position, Mouse_Button::Right);
		for (Entity* ship : selection.selected_entities_ptrs)
		{
			if (target) issue_attack(*ship, *target, keyboard.Key_LSHIFT.pressed_down);
			else issue_move(*ship, mouse.world_position, keyboard.Key_LSHIFT.pressed_down);
		}
	}

	if (mouse.Wheel.key_event == Key_Event::Released)
	{
		Context_Menu::open = true;
		Context_Menu::entity_clicked_on.reset();
		Context_Menu::screen_px_position = mouse.screen_position_in_pixels;
		Context_Menu::world_position = mouse.world_position;
		if (auto hit = pick_entity(mouse.world_position, Mouse_Button::Wheel))
			Context_Menu::entity_clicked_on = hit->get_reference();
	}

	if (mouse.Left_Button.pressed_down && mouse.drag_origin && *mouse.drag_origin != mouse.world_position)
	{
		const auto a = *mouse.drag_origin;
		const auto b = mouse.world_position;
		Linelist{Colors::Blue, Draw_Layer::GUI_Lower, Blend_Mode::Opaque,
			{a, {b.x, a.y}, {b.x, a.y}, b, b, {a.x, b.y}, {a.x, b.y}, a}}.Enqueue();
	}
}

void spawn_debug_explosion(Vector2d position, bool looping)
{
	auto system = nearest_systems(position).nearest;
	if (!system) return;
	auto& effects = system->c_star_system_ptr->Effects;
	auto& effect = effects.emplace_back(position, get_random_real_in_range(cosmetic_random, 0.0, 3.0),
		Vector2d{100, 100}, Colors::White, name_animation_map.at("exp_1"), Blend_Mode::Additive,
		Draw_Layer::Effects_Higher, Vector2d{0, 0}, false, 1.5f, Color{1.f, 0.8f, 0.3f}, 800.f);
	get<Animation>(effect.sprite.graphics).looping = looping;
}

void Process_Keyboard_Input()
{
	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureKeyboard) return;
	if (keyboard.Key_D.key_event == Key_Event::Pressed)
	{
		debug = not debug;
	}

	if (keyboard.Key_F1.key_event == Key_Event::Pressed) show_demo_window = !show_demo_window;
	if (keyboard.Key_E.key_event == Key_Event::Pressed) spawn_debug_explosion(mouse.world_position, true);
	if (keyboard.Key_R.key_event == Key_Event::Pressed) spawn_debug_explosion(mouse.world_position, false);

	if (keyboard.Key_A.key_event == Key_Event::Pressed && !Systems.empty())
	{
		const auto& spacecraft_entities = Systems.front()->c_star_system_ptr->spacecraft_entity_ptrs;

		for (size_t i = 1; i < spacecraft_entities.size(); ++i)
			issue_attack(*spacecraft_entities[i - 1], *spacecraft_entities[i], true);
	}

	if (keyboard.Key_S.key_event == Key_Event::Pressed)
	{
		for (Entity* entity : selection.selected_entities_ptrs)
		{
			if (entity->c_spacecraft_ptr != nullptr)
			{
				entity->c_spacecraft_ptr->Clear_Orders();
			}

			if (entity->c_weapons_ptr != nullptr)
			{
				entity->c_weapons_ptr->Stop();
			}

			if (entity->c_engines_ptr != nullptr)
			{
				entity->c_engines_ptr->Stop();
			}
		}
	}

	if (keyboard.Key_B.key_event == Key_Event::Pressed)
	{
		if (!find_system_at(mouse.world_position))
		{
			std::cout << "Construction requires a location inside a star system.\n";
			return;
		}
		for (Entity* selected_entity : selection.selected_entities_ptrs)
		{
			if (selected_entity->c_spacecraft_ptr && selected_entity->c_spacecraft_ptr->operational() && selected_entity->c_builder_ptr)
			{
				selected_entity->c_spacecraft_ptr->enqueue(order_data::construct{"GTSC Faustus",
																	   mouse.world_position});
			}
		}
	}
}

void Process_Mouse_Movement()
{
	const double mouse_pos_relative_x = mouse.screen_position_in_pixels.x / (double(screen_resolution.x) * 0.5);

	if (mouse_pos_relative_x < -0.95)
	{
		camera.target_position.x -= camera.get_zoom() * camera_scrolling_speed;
		Context_Menu::open = false;
	}
	else if (mouse_pos_relative_x > 0.95)
	{
		camera.target_position.x += camera.get_zoom() * camera_scrolling_speed;
		Context_Menu::open = false;
	}

	const double mouse_pos_relative_y = mouse.screen_position_in_pixels.y / (double(screen_resolution.y) * 0.5);

	if (mouse_pos_relative_y < -0.95)
	{
		camera.target_position.y -= camera.get_zoom() * camera_scrolling_speed;
		Context_Menu::open = false;
	}
	else if (mouse_pos_relative_y > 0.95)
	{
		camera.target_position.y += camera.get_zoom() * camera_scrolling_speed;
		Context_Menu::open = false;
	}
}

void update_camera_and_pointer()
{
	const auto& io = ImGui::GetIO();
	if (!io.WantCaptureKeyboard)
	{
		if (keyboard.Key_ADD.key_event == Key_Event::Pressed) camera.target_world_units_per_pixel *= 0.5;
		if (keyboard.Key_SUBTRACT.key_event == Key_Event::Pressed) camera.target_world_units_per_pixel *= 2.0;
	}
	if (mouse.sample_valid && !io.WantCaptureMouse)
	{
		if (mouse.wheel_turns != 0)
		{
			const double goal = Camera::bounded_zoom(camera.target_world_units_per_pixel * std::pow(1.5, mouse.wheel_turns));
			// Pan by the change in scale so the pixel under the wheel stays anchored during smoothing.
			camera.target_position = camera.position + Vector2d(mouse.screen_position_in_pixels) * (camera.get_zoom() - goal);
			camera.target_world_units_per_pixel = goal;
		}
		Process_Mouse_Movement();
	}
	camera.Step();
	mouse.update_world_position();
}

void Refresh_Input(nanoseconds elapsed)
{
	keyboard.Refresh_Key_State(elapsed);
	mouse.Refresh_Key_State(elapsed);
	if (mouse.sample_valid) mouse.Refresh_Movement();
}
