#include "ECS.h"

void draw_order_treenode(const Order& order)
{
	auto order_str = order.get_string();

	ImVec4 color{1, 1, 1, 1};

	switch (order.type())
	{
		case Order_Type::move:
		{
			color = {1.0, 1.0, 1.0, 1.0};
		}
		break;

		case Order_Type::move_sublight:
		{
			color = {0.5, 1.0, 0.5, 1.0};
		}
		break;

		case Order_Type::jump_intrasystem:
		{
			color = {0.5, 0.5, 1.0, 1.0};
		}
		break;

		case Order_Type::jump_intersystem:
		{
			color = {0.3, 1.0, 1.0, 1.0};
		}
		break;

		case Order_Type::attack:
		{
			color = {1.0, 0.0, 0.0, 1.0};
		}
		break;

		case Order_Type::colonize:
		case Order_Type::construct:
		{
			color = {0.0, 1.0, 0.0, 1.0};
		}
		break;
	}

	ImGui::PushStyleColor(ImGuiCol_Text, color);

	if (ImGui::TreeNode(to_string(order.id).c_str(), "%s", order_str.c_str()))
	{
		ImGui::PopStyleColor();

		if (order.Suborders.empty() == false)
		{
			for (const Order& suborder : order.Suborders)
			{
				draw_order_treenode(suborder);
			}
		}

		ImGui::TreePop();
	}
	else
	{
		ImGui::PopStyleColor();
	}
}

void Component::Selectable::Draw_Sidebar_Info()
{
	ImGui::Begin("Sidebar");

	float sidebar_width = float(screen_resolution.x) * 0.2f;
	const char* name_c_str = parent_entity_ptr->c_selectable_ptr->name.c_str();
	float text_width = ImGui::CalcTextSize(name_c_str).x;

	ImGui::SetCursorPosX((sidebar_width - text_width) * 0.5f);

	ImGui::TextColored({1.0f, 0.5f, 0.25f, 1.0f}, "%s", name_c_str);
	ImGui::Text(" ");

	Drawable* drawable = parent_entity_ptr->c_drawable_ptr;

	ImGui::TextColored({0.0f, 1.0f, 0.0f, 1.0f}, "Position:");
	ImGui::SameLine();
	ImGui::TextUnformatted((format("{:.1f}", drawable->sprite.getPosition().x) + " | " + format("{:.1f}", drawable->sprite.getPosition().y) + NEWL).c_str());

	ImGui::TextColored({0.0f, 1.0f, 0.0f, 1.0f}, "Orientation:");
	ImGui::SameLine();
	ImGui::TextUnformatted((format("{:.3f}", drawable->sprite.getRotation()) + NEWL).c_str());

	ImGui::TextColored({0.0f, 1.0f, 0.0f, 1.0f}, "In System:");
	ImGui::SameLine();

	if (drawable->in_system_ptr != nullptr)
	{
		ImGui::TextUnformatted(drawable->in_system_ptr->c_selectable_ptr->name.c_str());
	}
	else
	{
		ImGui::TextColored({0.5f, 0.5f, 0.5f, 1.0f}, "(none)");
	}

	if (parent_entity_ptr->c_dynamic_ptr != nullptr)
	{
		ImGui::TextColored({0.65f, 0.65f, 1.0f, 1.0f}, "Velocity:");
		ImGui::SameLine();
		ImGui::TextUnformatted((format("{:.3f}", parent_entity_ptr->c_dynamic_ptr->velocity.get_length())).c_str());
	}

	if (parent_entity_ptr->c_engines_ptr != nullptr)
	{
		ImGui::TextColored({0.65f, 0.65f, 1.0f, 1.0f}, "Sublight Destination:");
		ImGui::SameLine();

		optional<Vector2d>& destination_opt = parent_entity_ptr->c_engines_ptr->destination;
		if (destination_opt)
		{
			Vector2d destination = destination_opt.value();
			ImGui::TextUnformatted((format("{:.1f}", destination.x) + " | " + format("{:.1f}", destination.y)).c_str());
		}
		else
		{
			ImGui::TextColored({0.5f, 0.5f, 0.5f, 1.0f}, "(none)");
		}
	}

	if (parent_entity_ptr->c_jump_drive_ptr != nullptr)
	{
		ImGui::TextColored({0.0f, 0.0f, 1.0f, 1.0f}, "Jump drive charge:");
		ImGui::SameLine();
		ImGui::TextUnformatted(format("{:.2f}", parent_entity_ptr->c_jump_drive_ptr->charge).c_str());

		ImGui::TextColored({0.0f, 0.0f, 1.0f, 1.0f}, "Jump Destination:");
		ImGui::SameLine();

		variant<std::nullptr_t, Vector2d, Entity*>& destination_variant = parent_entity_ptr->c_jump_drive_ptr->destination;
		if (holds_alternative<Vector2d>(destination_variant))
		{
			Vector2d& destination = get<Vector2d>(destination_variant);
			ImGui::TextUnformatted((format("{:.1f}", destination.x) + " | " + format("{:.1f}", destination.y)).c_str());
		}
		else if (holds_alternative<Entity*>(destination_variant))
		{
			Entity* dest_system = get<Entity*>(destination_variant);
			ImGui::TextUnformatted(dest_system->c_selectable_ptr->name.c_str());
		}
		else // nullptr_t
		{
			ImGui::TextColored({0.5f, 0.5f, 0.5f, 1.0f}, "(none)");
		}
	}

	if (parent_entity_ptr->c_spacecraft_ptr != nullptr)
	{
		ImGui::TextColored({1.0f, 0.2f, 0.2f, 1.0f}, "Crew:");
		ImGui::SameLine();
		ImGui::TextUnformatted(to_string(parent_entity_ptr->c_spacecraft_ptr->crew).c_str());

		ImGui::TextColored({1.0f, 0.2f, 0.2f, 1.0f}, "HP:");
		ImGui::SameLine();
		ImGui::TextUnformatted(format("{:.2f}", parent_entity_ptr->c_spacecraft_ptr->hull_points).c_str());

		if (auto hull = parent_entity_ptr->c_spacecraft_ptr; hull->under_construction)
			ImGui::Text("Construction %.1f%%", 100.f * hull->construction_progress / hull->max_hull_points);

		if (ImGui::CollapsingHeader("Orders"))
		{
			if (parent_entity_ptr->c_spacecraft_ptr->orders().empty() == false)
			{
				for (const Order& order : parent_entity_ptr->c_spacecraft_ptr->orders())
				{
					draw_order_treenode(order);
				}
			}
			else
			{
				ImGui::TextColored({0.5f, 0.5f, 0.5f, 1.0f}, "(none)");
			}
		}
	}

	if (parent_entity_ptr->c_builder_ptr != nullptr)
	{
		ImGui::TextColored({0.0f, 1.0f, 0.0f, 1.0f}, "Construction speed mult:");
		ImGui::SameLine();
		ImGui::TextUnformatted(format("{:.2f}", parent_entity_ptr->c_builder_ptr->construction_speed_multiplier).c_str());

		ImGui::TextColored({0.0f, 1.0f, 0.0f, 1.0f}, "Constructee:");
		ImGui::SameLine();

		Entity* target = parent_entity_ptr->c_builder_ptr->build_target.resolve();
		ImGui::TextUnformatted(target ? target->c_selectable_ptr->name.c_str() : "(none)");
	}

	if (parent_entity_ptr->c_star_system_ptr != nullptr)
	{
		int num_stars = parent_entity_ptr->c_star_system_ptr->star_entity_ptrs.size();
		int num_jump_nodes = parent_entity_ptr->c_star_system_ptr->jump_node_entity_ptrs.size();
		int num_planets = parent_entity_ptr->c_star_system_ptr->planet_entity_ptrs.size();
		int num_spacecrafts = parent_entity_ptr->c_star_system_ptr->spacecraft_entity_ptrs.size();
		int num_drawables = parent_entity_ptr->c_star_system_ptr->drawable_entity_ptrs.size();

		int num_projectiles = parent_entity_ptr->c_star_system_ptr->Projectiles.size();
		int num_missiles = parent_entity_ptr->c_star_system_ptr->Missiles.size();
		int num_beams = parent_entity_ptr->c_star_system_ptr->Beams.size();

		int num_effects = parent_entity_ptr->c_star_system_ptr->Effects.size();
		int num_particles = parent_entity_ptr->c_star_system_ptr->Particles.size();

		string objects_str = "Stars: " + to_string(num_stars) + NEWL +
			"Jump Nodes: " + to_string(num_jump_nodes) + NEWL +
			"Planets: " + to_string(num_planets) + NEWL +
			"Spacecrafts: " + to_string(num_spacecrafts) + NEWL +
			"Drawables: " + to_string(num_drawables) + NEWL +

			"Projectiles: " + to_string(num_projectiles) + NEWL +
			"Missiles: " + to_string(num_missiles) + NEWL +
			"Beams: " + to_string(num_beams) + NEWL +

			"Effects: " + to_string(num_effects) + NEWL +
			"Particles: " + to_string(num_particles);

		ImGui::TextUnformatted(objects_str.c_str());
	}

	ImGui::End();
}

void Component::Selectable::Draw_Selection_Brackets()
{
	if (parent_entity_ptr->c_drawable_ptr->active_sprite != Active_Sprite::None)
	{
		Vector2d position;
		double scale_factor;

		if (parent_entity_ptr->c_drawable_ptr->icon and parent_entity_ptr->c_drawable_ptr->active_sprite == Active_Sprite::Icon)
		{
			position = parent_entity_ptr->c_drawable_ptr->icon->sprite.getPosition();
			scale_factor = parent_entity_ptr->c_drawable_ptr->icon->sprite.getScaling().get_length() / 4;
		}
		else
		{
			position = parent_entity_ptr->c_drawable_ptr->sprite.getPosition();
			scale_factor = parent_entity_ptr->c_drawable_ptr->sprite.getScaling().get_length() / 4;
		}

		Linelist line(Colors::Green, Draw_Layer::GUI_Lower, Blend_Mode::Opaque);
		vector<Vector2d>& vertices = line.vertices;

		vertices.reserve(16);

		vertices.emplace_back(position.x - 2 * scale_factor, position.y - scale_factor);
		vertices.emplace_back(position.x - 2 * scale_factor, position.y - 2 * scale_factor);
		vertices.emplace_back(position.x - 2 * scale_factor, position.y - 2 * scale_factor);
		vertices.emplace_back(position.x - scale_factor, position.y - 2 * scale_factor);

		vertices.emplace_back(position.x + scale_factor, position.y - 2 * scale_factor);
		vertices.emplace_back(position.x + 2 * scale_factor, position.y - 2 * scale_factor);
		vertices.emplace_back(position.x + 2 * scale_factor, position.y - 2 * scale_factor);
		vertices.emplace_back(position.x + 2 * scale_factor, position.y - scale_factor);

		vertices.emplace_back(position.x + 2 * scale_factor, position.y + scale_factor);
		vertices.emplace_back(position.x + 2 * scale_factor, position.y + 2 * scale_factor);
		vertices.emplace_back(position.x + 2 * scale_factor, position.y + 2 * scale_factor);
		vertices.emplace_back(position.x + scale_factor, position.y + 2 * scale_factor);

		vertices.emplace_back(position.x - scale_factor, position.y + 2 * scale_factor);
		vertices.emplace_back(position.x - 2 * scale_factor, position.y + 2 * scale_factor);
		vertices.emplace_back(position.x - 2 * scale_factor, position.y + 2 * scale_factor);
		vertices.emplace_back(position.x - 2 * scale_factor, position.y + scale_factor);

		line.Enqueue();
	}
}

void Component::Selectable::Destroy()
{
	selection.deselect(parent_entity_ptr);
}
