#include "ECS.h"

void Component::Dynamic::Step()
{
	Sprite& drawable_sprite = parent_entity_ptr->c_drawable_ptr->sprite;
	motion.reset();
	if (velocity != Vector2d{} || angular_velocity != 0)
		motion = Motion{drawable_sprite.getPosition(), drawable_sprite.getRotation(), angular_velocity};

	if (velocity.x != 0.0 or velocity.y != 0.0)
	{
		const auto start = drawable_sprite.getPosition();
		Vector2d new_position = start + velocity;
		// With large world coordinates, both endpoints can round just outside the
		// arrival circle even when this tick crosses its center.
		if (auto engines = parent_entity_ptr->c_engines_ptr; engines && engines->destination)
		{
			const auto goal = *engines->destination;
			const auto closest = findClosestPointOnLineSegment(start, new_position, goal);
			if (point_in_circle(closest, goal, engines->arrival_tolerance()))
				new_position = closest; // Engines::Step will stop the ship before orders are polled.
		}

		drawable_sprite.setPosition(new_position);

		optional<Icon>& icon_opt = parent_entity_ptr->c_drawable_ptr->icon;

		if (icon_opt)
		{
			icon_opt->sprite.setPosition(new_position);
		}
	}

	if (angular_velocity != 0.0)
	{
		drawable_sprite.setRotation(drawable_sprite.getRotation() + angular_velocity);
	}
}

void Component::Engines::Stop()
{
	parent_entity_ptr->c_dynamic_ptr->velocity = Vector2d(0.0, 0.0);
	parent_entity_ptr->c_dynamic_ptr->angular_velocity = 0;
	destination = std::nullopt;
}

void Component::Engines::Step()
{
	if (destination)
	{
		Vector2d current_position = parent_entity_ptr->c_drawable_ptr->sprite.getPosition();

		if (point_distance(destination.value(), current_position) <= arrival_tolerance())
		{
			Stop();
		}
		else
		{
			Vector2d accel_vector = (destination.value() - current_position).get_resized(acceleration);
			parent_entity_ptr->c_dynamic_ptr->velocity += accel_vector;

			if (parent_entity_ptr->c_dynamic_ptr->velocity.get_length() > max_speed)
			{
				parent_entity_ptr->c_dynamic_ptr->velocity.resize(max_speed);
			}

			double accel_angle = vector_to_angle_rad(accel_vector);
			double angle_difference_signed = angle_difference_rad(accel_angle, parent_entity_ptr->c_drawable_ptr->sprite.getRotation());

			if (abs(angle_difference_signed) <= max_angular_velocity / 2)
			{
				parent_entity_ptr->c_dynamic_ptr->angular_velocity = 0;
			}
			else
			{
				parent_entity_ptr->c_dynamic_ptr->angular_velocity += angle_difference_signed;

				if (abs(parent_entity_ptr->c_dynamic_ptr->angular_velocity) > max_angular_velocity)
				{
					parent_entity_ptr->c_dynamic_ptr->angular_velocity = clamp(parent_entity_ptr->c_dynamic_ptr->angular_velocity, -max_angular_velocity, max_angular_velocity);
				}
			}

		}
	}

	// Exhaust is cosmetic. Budget ten ticks of continuous thrust for a full 100-ship grid.
	constexpr size_t max_particles = 100 * 12 * 10;
	auto& drawable = *parent_entity_ptr->c_drawable_ptr;
	if (!destination || !drawable.in_system_ptr || drawable.active_sprite != Active_Sprite::Normal) return;
	auto& particles = drawable.in_system_ptr->c_star_system_ptr->Particles;
	auto& sprite = drawable.sprite;
	const auto exhaust = angle_rad_to_vector(sprite.getRotation()) * -5.0;
	for (int i = 0; i < 12 && particles.size() < max_particles; ++i)
	{
		const double y = get_random_real_in_range(cosmetic_random, -0.28, 0.28);
		const auto velocity = exhaust * get_random_real_in_range(cosmetic_random, 0.75, 1.25);
		particles.emplace_back(SpriteToWorldCoords({-0.5, y}, sprite), Vector2d{50, 50},
			Color{0.25f, 0.30f, 1.0f, 1.0f}, Draw_Layer::Effects_Higher, 10, velocity);
	}
}

void Component::Engines::Draw()
{
	if (destination)
	{
		Sprite{Shader_Lighting_Mode::no_lighting, Colors::Aqua, Draw_Layer::GUI_Lower, name_texture_atlas_subrect_map.at("marker"),
			Blend_Mode::Alpha, *destination, 0.0, {50.0, 50.0}}.Enqueue();
	}
	auto& drawable = *parent_entity_ptr->c_drawable_ptr;
	if (destination && drawable.in_system_ptr && drawable.active_sprite == Active_Sprite::Normal)
	{
		Light{false, Color{0.25f, 0.30f, 1.0f}, 600.0f, 1.8f,
			SpriteToWorldCoords({-0.5, -0.28}, drawable.sprite), SpriteToWorldCoords({-0.5, 0.28}, drawable.sprite)}.Enqueue();
	}
}

Component::Spacecraft::Spacecraft(Entity* owner, int crew_count) :
	Component_Base(owner), crew(crew_count)
{}

bool Component::Spacecraft::is_destroyed() const
{
	return hull_points <= 0.0f;
}

void Component::Spacecraft::Destroy()
{
	if (!parent_entity_ptr->c_drawable_ptr->in_system_ptr) return;

	double largest_dimension = std::max(parent_entity_ptr->c_drawable_ptr->sprite.getScaling().x,
										parent_entity_ptr->c_drawable_ptr->sprite.getScaling().y);
	double exp_size = largest_dimension * 4.0;
	parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Effects.emplace_back(Effect{parent_entity_ptr->c_drawable_ptr->sprite.getPosition(), get_random_real_in_range(cosmetic_random, 0.0, 3.0), {exp_size, exp_size}, Colors::White, name_animation_map.at("exp_1"),
									Blend_Mode::Additive, Draw_Layer::Effects_Higher, {0.0, 0.0}, false, 1.5, Color{1.0f, 0.8f, 0.1f}, 12000.0f});
}

// Run a pending leaf once, then poll it on later ticks. Removing a completed child
// exposes the next sibling or resumes the parent. Never retain a leaf across queue edits.
void Component::Spacecraft::Process_orders()
{
	if (!operational() || queue.empty()) return;
	auto& leaf = queue.front().active_leaf();
	if (leaf.state == Order_Status::Pending) leaf.Execute(parent_entity_ptr);
	else if (leaf.state == Order_Status::In_Progress) leaf.Check_if_finished(parent_entity_ptr);

	if (leaf.state == Order_Status::Failed)
	{
		// Siblings depend on this leg, but later commands are independent.
		leaf.Clear(parent_entity_ptr);
		queue.pop_front();
	}
	else if (queue.front().state == Order_Status::Finished)
		queue.pop_front();
	else
		queue.front().Delete_Finished_Suborders();
}

void Component::Spacecraft::Clear_Orders()
{
	// Cancel the active engine destination, jump, build or weapon target before
	// discarding its owner. Pending siblings have no component state to undo.
	if (!queue.empty()) queue.front().active_leaf().Clear(parent_entity_ptr);
	if (parent_entity_ptr->c_builder_ptr) parent_entity_ptr->c_builder_ptr->cancel();
	queue.clear();
}

Entity* create_spacecraft(const EntityTemplate& entity_template, Vector2d location, ShipStart start, const string& name)
{
	auto* system = find_system_at(location);
	if (!system) return nullptr;
	const auto& drive = entity_template.jump_drive;
	auto entity_it = Entity::Colony.emplace();
	optional<Icon> icon;
	if (entity_template.icon)
		icon.emplace(Colors::Green, Draw_Layer::Spacecrafts, Blend_Mode::Additive, entity_template.icon,
			Vector2d{screen_resolution.x * 0.036, screen_resolution.y * 0.032});
	entity_it->c_drawable_ptr = &*Component::Drawable::Colony.emplace(&*entity_it,
		Sprite{Shader_Lighting_Mode::normal_lighting, Colors::White, Draw_Layer::Spacecrafts, entity_template.graphics,
			Blend_Mode::Alpha, location, 0, entity_template.scaling, entity_template.glowmap_subrect_ptr}, icon);
	entity_it->c_collidable_ptr = &*Component::Collidable::Colony.emplace(&*entity_it, entity_template.collision_polygon_local);
	entity_it->c_dynamic_ptr = &*Component::Dynamic::Colony.emplace(&*entity_it,
			Vector2d{0.0, 0.0}, 0);
	if (entity_template.engines)
	{
		entity_it->c_engines_ptr = &*Component::Engines::Colony.emplace(&*entity_it,
			entity_template.engines->max_speed,
			entity_template.engines->acceleration,
			entity_template.engines->max_angular_velocity);
	}
	entity_it->c_selectable_ptr = &*Component::Selectable::Colony.emplace(&*entity_it,
			  name.empty() ? entity_template.name + to_string(entity_it->id) : name);

	entity_it->c_spacecraft_ptr = &*Component::Spacecraft::Colony.emplace(&*entity_it, entity_template.crew);
	auto& hull = *entity_it->c_spacecraft_ptr;
	hull.under_construction = start == ShipStart::UnderConstruction;
	hull.max_hull_points = entity_template.max_hull_points;
	hull.hull_points = hull.construction_progress =
		hull.under_construction ? min(1.f, hull.max_hull_points) : hull.max_hull_points;

	if (!entity_template.Turrets.empty())
	{
		entity_it->c_weapons_ptr = &*Component::Weapons::Colony.emplace(&*entity_it);

		for (const auto& turret : entity_template.Turrets)
			entity_it->c_weapons_ptr->Turrets.emplace_back(turret.weapon_id, &*entity_it,
				turret.mount_offset_local, name_texture_atlas_subrect_map.at("faustus"), Vector2d{50, 50});
	}

	if (drive)
	{
		entity_it->c_jump_drive_ptr = &*Component::Jump_Drive::Colony.emplace(&*entity_it,
			drive->charge, drive->charge_rate, drive->min_range, drive->max_range, drive->intersystem);
	}

	if (entity_template.ji_field && start != ShipStart::ReadyWithoutInhibitor)
	{
		entity_it->c_jump_inhibition_field_ptr = &*Component::Jump_Inhibition_Field::Colony.emplace(&*entity_it,
			entity_template.ji_field->radius, !hull.under_construction);

	}

	if (entity_template.builder)
	{
		entity_it->c_builder_ptr = &*Component::ShipBuilder::Colony.emplace(&*entity_it);
		entity_it->c_builder_ptr->construction_speed_multiplier = entity_template.builder->construction_speed_multiplier;
	}

	entity_it->set_system(system);
	return &*entity_it;
}

bool Component::ShipBuilder::Build(const string& entity_template_arg, Vector2d location)
{
	if (!parent_entity_ptr->c_spacecraft_ptr || !parent_entity_ptr->c_spacecraft_ptr->operational() ||
		!std::isfinite(construction_speed_multiplier) || construction_speed_multiplier <= 0) return false;

	// Queued requests can outlive the conditions under which they were issued.
	auto entry = entityTemplateMap.find(entity_template_arg);
	if (entry == entityTemplateMap.end() || build_target.is_valid())
	{
		return false;
	}
	const auto& entity_template = entry->second;
	if (!std::isfinite(entity_template.max_hull_points) || entity_template.max_hull_points <= 0) return false;
	const auto& drive = entity_template.jump_drive;
	if (drive && !Jump_Drive::valid_range(drive->min_range, drive->max_range)) return false;

	auto ship = create_spacecraft(entity_template, location, ShipStart::UnderConstruction);
	if (!ship) return false;
	build_target = ship->get_reference();
	return true;
}

void Component::ShipBuilder::cancel()
{
	auto target = build_target.resolve();
	build_target = {};
	if (target && target->c_spacecraft_ptr && target->c_spacecraft_ptr->under_construction)
		target->c_spacecraft_ptr->hull_points = 0;
}

void Component::ShipBuilder::Step()
{
	if (!parent_entity_ptr->c_spacecraft_ptr || !parent_entity_ptr->c_spacecraft_ptr->operational())
		return cancel();
	Entity* target = build_target.resolve();
	if (!target || !target->c_spacecraft_ptr || !target->c_spacecraft_ptr->under_construction)
	{
		build_target = {};
		return;
	}

	// Work adds newly built structure. Damage to existing structure survives completion.
	auto& hull = *target->c_spacecraft_ptr;
	const float next = min(hull.max_hull_points, hull.construction_progress + construction_speed_multiplier);
	hull.hull_points += next - hull.construction_progress;
	hull.construction_progress = next;
	if (next >= hull.max_hull_points)
	{
		hull.under_construction = false;
		if (target->c_jump_inhibition_field_ptr) target->c_jump_inhibition_field_ptr->active = true;
		build_target = {};
	}
}
