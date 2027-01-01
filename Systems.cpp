#include "ECS.h"
#include "Navigation.h"

Component::Star_System::Star_System(Entity* parent_entity_ptr_arg,
									double radius_arg) :
	Component_Base(parent_entity_ptr_arg),
	radius(radius_arg)
{
	Systems.emplace_back(parent_entity_ptr);
}

void Component::Star_System::Step_Particles()
{
	for (auto& particle : Particles) particle.Step();
	std::erase_if(Particles, [](const Particle& particle) { return particle.lifetime <= 0; });
}

void Component::Star_System::Step_Effects()
{
	for (auto& effect : Effects) effect.Step();
	std::erase_if(Effects, [](const Effect& effect) { return get<Animation>(effect.sprite.graphics).to_be_deleted; });
}

void Component::Star_System::Step_Ordnance()
{
	auto advance = [](auto& shots) {
		for (auto& shot : shots) shot.expired = shot.Step();
		std::erase_if(shots, [](const auto& shot) { return shot.expired; });
	};
	advance(Projectiles);
	advance(Missiles);
	advance(Beams);
}

void Component::Star_System::EnqueueVisible()
{
	if (parent_entity_ptr->c_drawable_ptr->sprite.get_sprite_bounding_box(true).intersects_rect(camera.world_rectangle) == false)
	{
		return;
	}

	for (Entity* star_ptr : star_entity_ptrs)
	{
		star_ptr->c_star_ptr->light.Enqueue();
	}

	for (Entity* entity_ptr : drawable_entity_ptrs)
	{
		entity_ptr->c_drawable_ptr->enqueue_sprite();
	}

	// draw star system radius circle
	int64_t circle_resolution = int64_t(radius / camera.relative_rectangle.size.x * 128);
	int64_t circle_resolution_clamped = clamp<int64_t>(circle_resolution, 12, 256);
	vector<Vector2d> radius_circle_vertices = GetCircleVertices(parent_entity_ptr->c_drawable_ptr->sprite.getPosition(), radius, circle_resolution_clamped);
	Linelist radius_circle{Colors::AliceBlue, Draw_Layer::Background_and_Universe, Blend_Mode::Opaque, radius_circle_vertices};
	radius_circle.Enqueue();

	Draw_Particles();
	Draw_Effects();
	Draw_Ordnance();
}

void Component::Star_System::Draw_Particles()
{
	for (Particle& particle : Particles)
	{
		particle.sprite.Enqueue();
	}
}

void Component::Star_System::Draw_Effects()
{
	for (Effect& effect : Effects)
	{
		effect.sprite.Enqueue();
		effect.light.Enqueue();
	}
}

void Component::Star_System::Draw_Ordnance()
{
	for (auto& pr : Projectiles) pr.Enqueue();
	for (auto& ms : Missiles)   ms.Enqueue();
	for (auto& bm : Beams)      bm.Enqueue();
}

SystemPlacement nearest_systems(Vector2d position, SystemScope scope)
{
	SystemPlacement result{position};
	for (auto system : Systems)
	{
		const auto distance = point_squared_distance(position, system->c_drawable_ptr->sprite.getPosition());
		if (scope == SystemScope::ContainingPoint)
		{
			const auto radius = system->c_star_system_ptr->radius;
			if (!(distance <= radius * radius)) continue;
		}
		if (distance < result.nearest_squared)
		{
			result.second = result.nearest;
			result.second_squared = result.nearest_squared;
			result.nearest = system;
			result.nearest_squared = distance;
		}
		else if (distance < result.second_squared)
		{
			result.second = system;
			result.second_squared = distance;
		}
	}
	return result;
}

Entity* find_system_at(Vector2d position)
{
	return nearest_systems(position, SystemScope::ContainingPoint).nearest;
}

Component::Jump_Drive::Jump_Drive(Entity* parent_entity_ptr_arg,
								  float charge_arg,
								  float charge_rate_arg,
								  double min_range_arg,
								  double max_range_arg,
								  bool intersystem_arg) :
	Component_Base(parent_entity_ptr_arg),
	charge(charge_arg),
	charge_rate(charge_rate_arg),
	min_range(min_range_arg),
	max_range(max_range_arg),
	intersystem(intersystem_arg)
{}

static bool inhibits_ship(const Entity& emitter, const Entity& ship)
{
	return &emitter != &ship && emitter.c_jump_inhibition_field_ptr->active &&
		(!emitter.c_spacecraft_ptr || emitter.c_spacecraft_ptr->operational());
}

optional<Vector2d> uninhibited_approach(const Entity& ship, Vector2d start, Vector2d goal)
{
	auto system = ship.c_drawable_ptr->in_system_ptr;
	if (!system) return std::nullopt;
	vector<InhibitionCircle> fields;
	for (auto emitter : system->c_star_system_ptr->jump_inhibition_entity_ptrs)
		if (inhibits_ship(*emitter, ship))
			fields.push_back({emitter->c_drawable_ptr->sprite.getPosition(), emitter->c_jump_inhibition_field_ptr->radius});
	return jump_approach_point(start, goal, fields);
}

Entity* inhibiting_field_at(const Entity& ship, Vector2d position)
{
	auto system = ship.c_drawable_ptr->in_system_ptr;
	if (!system) return nullptr;

	// An emitter can use its own drive. Its field still blocks other ships.
	for (Entity* emitter : system->c_star_system_ptr->jump_inhibition_entity_ptrs)
	{
		auto field = emitter->c_jump_inhibition_field_ptr;
		if (!inhibits_ship(*emitter, ship)) continue;
		if (point_in_circle(position, emitter->c_drawable_ptr->sprite.getPosition(), field->radius))
			return emitter;
	}
	return nullptr;
}

Entity* linked_system(Entity* node)
{
	if (!node || !node->c_jump_node_ptr || !node->c_drawable_ptr || !node->c_collidable_ptr) return nullptr;
	auto other = node->c_jump_node_ptr->destination_node_ptr;
	return other && other->c_drawable_ptr ? other->c_drawable_ptr->in_system_ptr : nullptr;
}

Entity* find_jump_node(Entity* origin, Entity* target)
{
	if (!origin || !origin->c_star_system_ptr || !target) return nullptr;
	for (Entity* node : origin->c_star_system_ptr->jump_node_entity_ptrs)
	{
		if (linked_system(node) == target) return node;
	}
	return nullptr;
}

void Component::Jump_Drive::Step()
{
	if (parent_entity_ptr->c_spacecraft_ptr && !parent_entity_ptr->c_spacecraft_ptr->operational()) return;
	if (!can_charge() || !parent_entity_ptr->c_drawable_ptr->in_system_ptr)
	{
		destination = nullptr;
		return;
	}
	if (charge < 100.0f)
	{
		charge += charge_rate;
	}

	charge = clamp(charge, 0.0f, 100.0f);

	if (holds_alternative<Vector2d>(destination))
	{
		Vector2d current_position = parent_entity_ptr->c_drawable_ptr->sprite.getPosition();
		Vector2d destination_position = get<Vector2d>(destination);

		double destination_distance_from_system_center = point_distance(parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_drawable_ptr->sprite.getPosition(), destination_position);

		if (destination_distance_from_system_center > parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->radius)
		{
			destination = std::nullptr_t();
		}
		else
		{
			auto distance = point_distance(current_position, destination_position);

			// A mobile field may have reached either endpoint while the drive charged.
			if (inhibiting_field_at(*parent_entity_ptr, current_position) ||
				inhibiting_field_at(*parent_entity_ptr, destination_position) ||
				distance < min_range or
				distance > max_range)
			{
				destination = std::nullptr_t();
			}
			else if (charge == 100.0f)
			{
				if (auto dynamic = parent_entity_ptr->c_dynamic_ptr) dynamic->motion.reset();
				parent_entity_ptr->c_drawable_ptr->sprite.setPosition(destination_position);

				optional<Icon>& icon_opt = parent_entity_ptr->c_drawable_ptr->icon;

				if (icon_opt)
				{
					icon_opt->sprite.setPosition(destination_position);
				}

				destination = std::nullptr_t();
				charge = 0.0f;
			}

		}
	}
	else if (holds_alternative<Entity*>(destination)) // intersystem jump
	{
		Entity* destination_system = get<Entity*>(destination);

		auto origin = parent_entity_ptr->c_drawable_ptr->in_system_ptr;
		auto origin_jump_node_ptr = find_jump_node(origin, destination_system);
		if (!intersystem || !origin_jump_node_ptr ||
			!origin_jump_node_ptr->c_collidable_ptr->point_collides(parent_entity_ptr->c_drawable_ptr->sprite.getPosition()))
		{
			destination = nullptr;
			return;
		}

		if (charge == 100.0f)
		{
			Vector2d destination_node_pos = origin_jump_node_ptr->c_jump_node_ptr->destination_node_ptr->c_drawable_ptr->sprite.getPosition();
			if (auto dynamic = parent_entity_ptr->c_dynamic_ptr) dynamic->motion.reset();
			parent_entity_ptr->c_drawable_ptr->sprite.setPosition(destination_node_pos);

			optional<Icon>& icon_opt = parent_entity_ptr->c_drawable_ptr->icon;

			if (icon_opt)
			{
				icon_opt->sprite.setPosition(destination_node_pos);
			}

			destination = std::nullptr_t();
			charge = 0.0f;

			parent_entity_ptr->set_system(destination_system);
			if (parent_entity_ptr->c_weapons_ptr) parent_entity_ptr->c_weapons_ptr->Stop();
		}
	}
}

void Component::Jump_Inhibition_Field::Draw()
{
	if (!active) return;
	Linelist{Colors::Orange, Draw_Layer::GUI_Lower, Blend_Mode::Additive,
		GetCircleVertices(parent_entity_ptr->c_drawable_ptr->sprite.getPosition(), radius, 128)}.Enqueue();
}

Component::Jump_Inhibition_Field::Jump_Inhibition_Field(Entity* owner, double field_radius, bool enabled) :
	Component_Base(owner), radius(field_radius), active(enabled)
{}

void Component::Jump_Inhibition_Field::Destroy()
{
	if (auto system = parent_entity_ptr->c_drawable_ptr->in_system_ptr)
		std::erase(system->c_star_system_ptr->jump_inhibition_entity_ptrs, parent_entity_ptr);
}
