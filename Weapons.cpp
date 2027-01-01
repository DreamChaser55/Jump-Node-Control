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
