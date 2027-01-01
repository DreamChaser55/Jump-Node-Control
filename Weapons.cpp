#include "ECS.h"

// No pursuit through nodes. An in-flight weapon also belongs to its launch system.
Entity* combat_target(Entity* source, EntityHandle reference, const Component::Star_System* launch_system)
{
	Entity* target = reference.resolve();
	if (!source || !source->c_spacecraft_ptr || !source->c_spacecraft_ptr->operational() ||
		!source->c_drawable_ptr || !target || target == source || !target->c_spacecraft_ptr ||
		!target->c_drawable_ptr || !target->c_collidable_ptr) return nullptr;

	auto system = source->c_drawable_ptr->in_system_ptr;
	if (!system || !system->c_star_system_ptr || system != target->c_drawable_ptr->in_system_ptr) return nullptr;
	if (launch_system && launch_system != system->c_star_system_ptr) return nullptr;
	return target;
}

void Component::Weapons::Step()
{
	if (!parent_entity_ptr->c_spacecraft_ptr || !parent_entity_ptr->c_spacecraft_ptr->operational()) return;
	for (Turret& turret : Turrets)
	{
		Vector2d turret_position = SpriteToWorldCoords(turret.mount_offset_local, parent_entity_ptr->c_drawable_ptr->sprite);

		turret.sprite.setPosition(turret_position);

		const auto weapon = weapon_definition(turret.weapon_id);
		if (turret.reload_timer > 0) --turret.reload_timer;

		if (turret.target_entity.id != 0)
		{
			if (Entity* target = combat_target(parent_entity_ptr, turret.target_entity))
			{
				Vector2d target_position = target->c_drawable_ptr->sprite.getPosition();
				Vector2d vector_to_target = target_position - turret_position;
				double angle_to_target = vector_to_angle_rad(vector_to_target);

				if (turret.reload_timer == 0)
				{
					switch (turret.weapon_id)
					{
					case WeaponId::Ravager_Cannon:
					{
						turret.sprite.setRotation(angle_to_target);

						auto& projectiles_vect = parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Projectiles;
						parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Effects.emplace_back(
							Effect{turret_position, get_random_real_in_range(cosmetic_random, 0.0, 3.0), {120.0, 120.0}, Color{0.2f, 0.2f, 1.0f, 1.0f}, name_animation_map.at("muzzle_flash"),
							Blend_Mode::Additive, Draw_Layer::Effects_Higher, {0.0, 0.0}, false, 1.5, Color{0.2f, 0.2f, 1.0f}, 800.0f}
						);

						Vector2d velocity = vector_to_target == Vector2d{0, 0} ? vector_to_target : vector_to_target.get_resized(8.0);
						double direction = vector_to_angle_rad(velocity);
						projectiles_vect.emplace_back(
							Projectile{parent_entity_ptr->get_reference(), turret.target_entity, weapon.damage, velocity, 60.0f * 10, Colors::White, name_texture_atlas_subrect_map.at("mass_driver"),
							Blend_Mode::Additive, turret_position, direction, Vector2d{50.0, 50.0}, Color{0.2f, 0.2f, 1.0f}, 1000.0f,
							parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr}
						);
						break;
					}
					case WeaponId::Stinger_Missile:
					{
						turret.sprite.setRotation(parent_entity_ptr->c_drawable_ptr->sprite.getRotation());

						auto& missiles_vect = parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Missiles;
						parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Effects.emplace_back(
							Effect{turret_position, get_random_real_in_range(cosmetic_random, 0.0, 3.0), {120.0, 120.0}, {1.0f, 0.9f, 0.5f, 1.0f}, name_animation_map.at("muzzle_flash"),
							Blend_Mode::Additive, Draw_Layer::Effects_Higher, {0.0, 0.0}, false, 1.5, Color{1.0f, 0.9f, 0.5f}, 800.0f}
						);

						missiles_vect.emplace_back(
							Missile{parent_entity_ptr->get_reference(), turret.target_entity, weapon.damage, 8.0, deg_to_rad(2.0), 60.0f * 10, Colors::White, name_texture_atlas_subrect_map.at("missile"),
							Blend_Mode::Alpha, turret_position, parent_entity_ptr->c_drawable_ptr->sprite.getRotation(), Vector2d{330, 63}/8.0, Color{1.0f, 1.0f, 0.8f}, 800.0f,
							parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr}
						);
						break;
					}
					case WeaponId::Winter_King_Beam:
					{
						turret.sprite.setRotation(angle_to_target);

						auto& beams_vect = parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr->Beams;
						Vector2f endpoint1{get_random_real_in_range(combat_random, -0.5f, 0.5f), get_random_real_in_range(combat_random, -0.5f, 0.5f)};
						Vector2f endpoint2{get_random_real_in_range(combat_random, -0.5f, 0.5f), get_random_real_in_range(combat_random, -0.5f, 0.5f)};

						beams_vect.emplace_back(
							Beam{*parent_entity_ptr, turret.mount_offset_local, *target, endpoint1, endpoint2, weapon.damage, 60.0f * 5,
							Color{1.0f, 0.1f, 0.1f}, 1000.0f, Colors::Red,
							parent_entity_ptr->c_drawable_ptr->in_system_ptr->c_star_system_ptr}
						);
						break;
					}
					}
					turret.reload_timer = weapon.reload_ticks;
				}
			}
			else
			{
				turret.target_entity = {};
			}
		}

		if (turret.target_entity.id == 0)
		{
			turret.sprite.setRotation(parent_entity_ptr->c_drawable_ptr->sprite.getRotation());
		}

	}
}

void Component::Weapons::Attack_Entity(EntityHandle& entity_ref)
{
	if (!combat_target(parent_entity_ptr, entity_ref)) return Stop();
	for (Turret& turret : Turrets)
	{
		turret.target_entity = entity_ref;
	}
}

void Component::Weapons::Stop()
{
	for (Turret& turret : Turrets)
	{
		turret.target_entity = {};
	}
}

Turret::Turret(WeaponId id, Entity* parent_spacecraft_ptr_arg,
			   Vector2d mount_offset, Texture_Atlas_Subrect* sprite_texture_subrect_arg, Vector2d sprite_scaling_arg) :
	weapon_id(id),
	reload_timer(weapon_definition(id).reload_ticks),
	parent_spacecraft_ptr(parent_spacecraft_ptr_arg),
	mount_offset_local(mount_offset),
	sprite(Shader_Lighting_Mode::normal_lighting, Colors::White, Draw_Layer::Effects_Higher, sprite_texture_subrect_arg, Blend_Mode::Alpha,
		   SpriteToWorldCoords(mount_offset, parent_spacecraft_ptr_arg->c_drawable_ptr->sprite), parent_spacecraft_ptr_arg->c_drawable_ptr->sprite.getRotation(), sprite_scaling_arg)
{}

bool hit_along_path(Entity& target, Component::Star_System& system, Vector2d start, Vector2d end, float damage)
{
	auto hit = target.c_collidable_ptr->first_hit_during_tick(start, end);
	if (!hit) return false;
	system.Effects.emplace_back(Effect{*hit, get_random_real_in_range(cosmetic_random, 0.0, 3.0),
		{130.0, 130.0}, Colors::White, name_animation_map.at("exp_1"), Blend_Mode::Additive,
		Draw_Layer::Effects_Higher, {0.0, 0.0}, false, 1.5, Color{1.0f, 0.8f, 0.1f}, 800.0f});
	target.c_spacecraft_ptr->hull_points -= damage;
	return true;
}

bool Projectile::Step()
{
	Entity* target = combat_target(origin_entity.resolve(), target_entity, owning_system);
	if (!target || !owning_system || lifetime <= 0) return true;
	const auto start = sprite.getPosition();
	sprite.translate(velocity);
	light.position1 = sprite.getPosition();
	--lifetime;
	return hit_along_path(*target, *owning_system, start, sprite.getPosition(), damage) || lifetime <= 0;
}

bool Missile::Step()
{
	Entity* target = combat_target(origin_entity.resolve(), target_entity, owning_system);
	if (!target || !owning_system || lifetime <= 0) return true;

	Vector2d current_pos = sprite.getPosition();
	Vector2d direction_to_target = target->c_drawable_ptr->sprite.getPosition() - current_pos;

	double angle_to_target = vector_to_angle_rad(direction_to_target);

	double current_rot = sprite.getRotation();
	double angle_difference_signed = angle_difference_rad(angle_to_target, current_rot);

	if (abs(angle_difference_signed) <= turn_rate / 2) //rotation finished
	{
		sprite.setRotation(angle_to_target);
	}
	else //rotation not finished
	{
		sprite.setRotation(current_rot + clamp(angle_difference_signed, -turn_rate, turn_rate));
	}

	Vector2d velocity = angle_rad_to_vector(sprite.getRotation()).get_resized(speed);
	sprite.setPosition(current_pos + velocity);

	Vector2d engine_pos = SpriteToWorldCoords({-0.5, 0.0}, sprite);
	light.position1 = engine_pos;

	int modulus = int(lifetime) % 2;
	if (modulus == 0)
	{
		owning_system->Effects.emplace_back(Effect{engine_pos, get_random_real_in_range(cosmetic_random, 0.0, 5.0), {30.0, 30.0}, Colors::White, name_animation_map.at("missile_trail_1"),
														Blend_Mode::Alpha, Draw_Layer::Effects_Higher, velocity.get_negated() / 2.0, true, 0.0, Color{0.0f, 0.0f, 0.0f}, 0.0f});
	}

	--lifetime;
	return hit_along_path(*target, *owning_system, current_pos, sprite.getPosition(), damage) || lifetime <= 0;
}

struct BeamPath
{
	Vector2d end;
	bool hit;
};

static BeamPath trace_beam(Vector2d origin, Entity& target, Vector2f offset)
{
	const auto aim = SpriteToWorldCoords(offset, target.c_drawable_ptr->sprite);
	// A miss continues past the aim point. Test the full visible segment at the
	// current pose, so the effect, light and damage all stop at the same surface.
	const auto far_end = origin + (aim - origin) * 2.;
	const auto hit = target.c_collidable_ptr->first_hit(origin, far_end);
	return {hit.value_or(far_end), hit.has_value()};
}

Beam::Beam(Entity& source,
		   Vector2d mount_offset_arg,
		   Entity& target,
		   Vector2f endpoint1_offset_arg,
		   Vector2f endpoint2_offset_arg,
		   float damage_arg,
		   float lifetime_arg,
		   Color light_diffuse_arg,
		   float light_intensity_arg,
		   Color color_arg,
		   Component::Star_System* owning_system_arg) :
	origin_entity(source.get_reference()),
	mount_offset_local(mount_offset_arg),
	target_entity(target.get_reference()),
	endpoint1_offset(endpoint1_offset_arg),
	endpoint2_offset(endpoint2_offset_arg),
	current_endpoint_offset(endpoint1_offset_arg),
	damage(damage_arg),
	lifetime(lifetime_arg),
	remaining_lifetime(lifetime_arg)
{
	auto origin = SpriteToWorldCoords(mount_offset_local, source.c_drawable_ptr->sprite);
	const auto endpoint = trace_beam(origin, target, current_endpoint_offset).end;
	auto long_dimension = endpoint - origin;
	auto position = origin + long_dimension / 2.0;
	auto rotation = vector_to_angle_rad(long_dimension);
	auto scaling = Vector2d(long_dimension.get_length(), 5.0);

	sprite = Sprite{Shader_Lighting_Mode::no_lighting, color_arg, Draw_Layer::Effects_Higher, name_texture_atlas_subrect_map.at("beam"), Blend_Mode::Additive,
	position, rotation, scaling};

	light = Light{false, light_diffuse_arg, light_intensity_arg, 1.5, origin, endpoint};

	muzzle_glow = Sprite_Translatable_Only{Shader_Lighting_Mode::no_lighting, Colors::White, Draw_Layer::Effects_Higher, *name_animation_map.at("redbeamglow"), Blend_Mode::Additive,
	origin, 0.0, {100.0, 100.0}};
	owning_system = owning_system_arg;
}

bool Beam::Step()
{
	remaining_lifetime--;

	Entity* source = origin_entity.resolve();
	Entity* target = combat_target(source, target_entity, owning_system);
	if (remaining_lifetime <= 0 || !owning_system || !target)
	{
		return true;
	}

	float beam_progress = 1.0f - (remaining_lifetime / lifetime);
	current_endpoint_offset = lerp_vectors(endpoint1_offset, endpoint2_offset, beam_progress);

	Vector2d origin = SpriteToWorldCoords(mount_offset_local, source->c_drawable_ptr->sprite);

	muzzle_glow.setPosition(origin);

	if (muzzle_glow.graphics.index() == 1)
	{
		Animation& animation = get<Animation>(muzzle_glow.graphics);
		animation.advance();
	}

	const auto [endpoint, hit] = trace_beam(origin, *target, current_endpoint_offset);
	if (hit)
	{
		if (get_random_int_in_range(cosmetic_random, 0, 9) < 3)
		{
			owning_system->Effects.emplace_back(Effect{endpoint, get_random_real_in_range(cosmetic_random, 0.0, 3.0), {130.0, 130.0}, Colors::White, name_animation_map.at("exp_1"),
															Blend_Mode::Additive, Draw_Layer::Effects_Higher, {0.0, 0.0}, false, 1.5, Color{1.0f, 0.8f, 0.1f}, 350.0f});
		}

		target->c_spacecraft_ptr->hull_points -= damage;
	}
	const auto span = endpoint - origin;
	sprite.setPosition(origin + span / 2.);
	sprite.setRotation(vector_to_angle_rad(span));
	sprite.setScaling({span.get_length(), 12. / 2.2});

	light.position1 = origin;
	light.position2 = endpoint;

	return false;
}
