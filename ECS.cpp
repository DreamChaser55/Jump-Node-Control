#include "ECS.h"

vector<Entity*> Systems;

namespace Component
{
	colony<Drawable> Drawable::Colony;
	colony<Collidable> Collidable::Colony;
	colony<Dynamic> Dynamic::Colony;
	colony<Engines> Engines::Colony;
	colony<Weapons> Weapons::Colony;
	colony<Selectable> Selectable::Colony;
	colony<Star_System> Star_System::Colony;
	colony<Jump_Node> Jump_Node::Colony;
	colony<Star> Star::Colony;
	colony<Planet> Planet::Colony;
	colony<Spacecraft> Spacecraft::Colony;
	colony<Jump_Drive> Jump_Drive::Colony;
	colony<Jump_Inhibition_Field> Jump_Inhibition_Field::Colony;
	colony<ShipBuilder> ShipBuilder::Colony;
}

int64_t Entity::id_counter = 0;
colony<Entity> Entity::Colony;
unordered_map<int64_t, Entity*> Entity::live_entities_by_id;

void Component::Drawable::advance_animation()
{
	if (auto animation = std::get_if<Animation>(&sprite.graphics)) animation->advance();
	if (icon)
	{
		if (auto animation = std::get_if<Animation>(&icon->sprite.graphics)) animation->advance();
	}
}

void Component::Drawable::update_visual_state()
{
	if (!icon) return;
	icon->sprite.setPosition(sprite.getPosition());
	icon->sprite.setScaling(icon->size_on_screen * camera.get_zoom());
	if (camera.view_size_world.x >= icon_culling_view_size) active_sprite = Active_Sprite::None;
	else active_sprite = icon->sprite.getScaling().get_length() > sprite.getScaling().get_length()
		? Active_Sprite::Icon : Active_Sprite::Normal;
}

void Component::Drawable::enqueue_sprite()
{
	if (parent_entity_ptr->c_spacecraft_ptr && parent_entity_ptr->c_spacecraft_ptr->is_destroyed()) return;
	if (active_sprite == Active_Sprite::Normal) sprite.Enqueue();
	else if (active_sprite == Active_Sprite::Icon && icon) icon->sprite.Enqueue();
}

// Colonies own the objects. Register a complete entity after its components are
// attached, transfer all indexes together on jumps and detach before removal.
void Entity::set_system(Entity* destination)
{
	if (!c_drawable_ptr) return;
	auto previous = c_drawable_ptr->in_system_ptr;
	if (destination && !destination->c_star_system_ptr)
		throw std::invalid_argument("Destination has no star system");

	auto update = [&](auto member, bool present) {
		if (!present) return;
		if (previous) std::erase(previous->c_star_system_ptr->*member, this);
		if (destination)
		{
			auto& entries = destination->c_star_system_ptr->*member;
			if (previous && previous != destination) std::erase(entries, this);
			entries.push_back(this);
		}
	};
	using System = Component::Star_System;
	update(&System::drawable_entity_ptrs, true);
	update(&System::spacecraft_entity_ptrs, c_spacecraft_ptr != nullptr);
	update(&System::jump_inhibition_entity_ptrs, c_jump_inhibition_field_ptr != nullptr);
	update(&System::jump_node_entity_ptrs, c_jump_node_ptr != nullptr);
	update(&System::star_entity_ptrs, c_star_ptr != nullptr);
	update(&System::planet_entity_ptrs, c_planet_ptr != nullptr);
	c_drawable_ptr->in_system_ptr = destination;
}

bool Component::Collidable::point_collides(Vector2d point) const
{
	auto& sprite = parent_entity_ptr->c_drawable_ptr->sprite;
	if (const auto* polygon = std::get_if<vector<Vector2d>>(&radius_or_polygon))
		return point_in_polygon(*polygon, WorldToSpriteCoords(point, sprite));
	return point_distance(sprite.getPosition(), point) < get<double>(radius_or_polygon);
}

optional<Vector2d> Component::Collidable::first_hit(Vector2d start, Vector2d end) const
{
	auto& sprite = parent_entity_ptr->c_drawable_ptr->sprite;
	const auto travel = end - start;
	if (auto radius = std::get_if<double>(&radius_or_polygon))
	{
		const auto offset = start - sprite.getPosition();
		const double outside = offset.get_squared_length() - *radius * *radius;
		if (outside <= 0) return start;
		const double length_sq = travel.get_squared_length();
		const double projection = -vector_dot_product(offset, travel);
		if (length_sq == 0 || projection <= 0) return std::nullopt;
		const double discriminant = projection * projection - length_sq * outside;
		if (discriminant < 0) return std::nullopt;
		const double t = outside / (projection + std::sqrt(discriminant));
		if (t <= 1) return start + travel * t;
		return std::nullopt;
	}

	// Intersect in hull-local coordinates. The segment parameter is unchanged by the transform.
	const auto& polygon = get<vector<Vector2d>>(radius_or_polygon);
	if (polygon.size() < 3) return std::nullopt;
	const auto p = WorldToSpriteCoords(start, sprite);
	if (point_in_polygon(polygon, p)) return start;
	const auto delta = WorldToSpriteCoords(end, sprite) - p;
	const double length_sq = delta.get_squared_length();
	if (length_sq == 0) return std::nullopt;
	double first = std::numeric_limits<double>::infinity();
	for (size_t i = 0; i < polygon.size(); ++i)
	{
		const auto edge = polygon[(i + 1) % polygon.size()] - polygon[i];
		const auto offset = polygon[i] - p;
		const double denom = vector_cross_product(delta, edge);
		if (denom == 0)
		{
			if (vector_cross_product(offset, delta) != 0) continue;
			const double a = vector_dot_product(offset, delta) / length_sq;
			const double b = vector_dot_product(offset + edge, delta) / length_sq;
			if (max(a, b) >= 0) first = min(first, max(0., min(a, b)));
			continue;
		}
		const double t = vector_cross_product(offset, edge) / denom;
		const double u = vector_cross_product(offset, delta) / denom;
		if (t >= 0 && u >= 0 && u <= 1) first = min(first, t);
	}
	if (first <= 1) return start + travel * first;
	return std::nullopt;
}

Entity* EntityHandle::resolve() const
{
	if (id == 0) return nullptr;

	const auto it = Entity::live_entities_by_id.find(id);
	if (it == Entity::live_entities_by_id.end()) return nullptr;

	Entity* entity = it->second;
	if (entity->c_spacecraft_ptr && entity->c_spacecraft_ptr->is_destroyed()) return nullptr;
	return entity;
}

Component::Drawable::Drawable(Entity* owner, Sprite body, optional<Icon> marker) :
	Component_Base(owner), sprite(std::move(body)), icon(std::move(marker))
{
	if (icon) icon->sprite.setPosition(sprite.getPosition());
}

void Entity::Step()
{
	if (c_spacecraft_ptr && c_spacecraft_ptr->is_destroyed())
	{
		return;
	}

	if (c_drawable_ptr != nullptr)
	{
		c_drawable_ptr->advance_animation();
	}
	if (c_spacecraft_ptr && c_spacecraft_ptr->under_construction) return;

	if (c_dynamic_ptr != nullptr)
	{
		c_dynamic_ptr->Step();
	}

	if (c_engines_ptr != nullptr)
	{
		c_engines_ptr->Step();
	}

	if (c_spacecraft_ptr != nullptr)
	{
		c_spacecraft_ptr->Process_orders();
	}

	if (c_jump_drive_ptr != nullptr)
	{
		c_jump_drive_ptr->Step();
	}

}

void Entity::Draw()
{
	if (c_drawable_ptr && !c_drawable_ptr->in_system_ptr) c_drawable_ptr->enqueue_sprite();
	if (c_spacecraft_ptr && !c_spacecraft_ptr->operational()) return;
	if (c_engines_ptr) c_engines_ptr->Draw();
	if (c_star_system_ptr) c_star_system_ptr->EnqueueVisible();
	if (c_weapons_ptr && c_drawable_ptr->active_sprite == Active_Sprite::Normal)
	{
		for (auto& turret : c_weapons_ptr->Turrets) turret.sprite.Enqueue();
	}
	if (c_jump_inhibition_field_ptr != nullptr)
	{
		c_jump_inhibition_field_ptr->Draw();
	}

	if (debug and c_collidable_ptr != nullptr)
	{
		if (holds_alternative<vector<Vector2d>>(c_collidable_ptr->radius_or_polygon))
		{
			const auto& polygon = get<vector<Vector2d>>(c_collidable_ptr->radius_or_polygon);

			vector<Vector2d> worldspace_polygon;
			worldspace_polygon.reserve(polygon.size());

			for (const auto& point : polygon)
			{
				worldspace_polygon.emplace_back(SpriteToWorldCoords(point, c_drawable_ptr->sprite));
			}

			Linelist{Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Opaque, linestrip_to_linelist(worldspace_polygon)}.Enqueue();
		}
		else
		{
			double radius = get<double>(c_collidable_ptr->radius_or_polygon);
			vector<Vector2d> vertices = GetCircleVertices(c_drawable_ptr->sprite.getPosition(), radius, 32);
			Linelist{Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Opaque, vertices}.Enqueue();
		}
	}
}

void Entity::Destroy_Components()
{
	if (c_builder_ptr) c_builder_ptr->cancel();
	if (c_selectable_ptr) c_selectable_ptr->Destroy();
	// The explosion belongs to the old system.
	if (c_spacecraft_ptr) c_spacecraft_ptr->Destroy();
	set_system(nullptr);
}

void Entity::Erase_Components()
{
	if (c_drawable_ptr != nullptr)
	{
		Component::Drawable::Colony.erase(Component::Drawable::Colony.get_iterator(c_drawable_ptr));
	}

	if (c_collidable_ptr != nullptr)
	{
		Component::Collidable::Colony.erase(Component::Collidable::Colony.get_iterator(c_collidable_ptr));
	}

	if (c_dynamic_ptr != nullptr)
	{
		Component::Dynamic::Colony.erase(Component::Dynamic::Colony.get_iterator(c_dynamic_ptr));
	}

	if (c_engines_ptr != nullptr)
	{
		Component::Engines::Colony.erase(Component::Engines::Colony.get_iterator(c_engines_ptr));
	}

	if (c_selectable_ptr != nullptr)
	{
		Component::Selectable::Colony.erase(Component::Selectable::Colony.get_iterator(c_selectable_ptr));
	}

	if (c_star_system_ptr != nullptr)
	{
		Component::Star_System::Colony.erase(Component::Star_System::Colony.get_iterator(c_star_system_ptr));
	}

	if (c_jump_node_ptr != nullptr)
	{
		Component::Jump_Node::Colony.erase(Component::Jump_Node::Colony.get_iterator(c_jump_node_ptr));
	}

	if (c_star_ptr != nullptr)
	{
		Component::Star::Colony.erase(Component::Star::Colony.get_iterator(c_star_ptr));
	}

	if (c_planet_ptr != nullptr)
	{
		Component::Planet::Colony.erase(Component::Planet::Colony.get_iterator(c_planet_ptr));
	}

	if (c_spacecraft_ptr != nullptr)
	{
		Component::Spacecraft::Colony.erase(Component::Spacecraft::Colony.get_iterator(c_spacecraft_ptr));
	}

	if (c_weapons_ptr != nullptr)
	{
		Component::Weapons::Colony.erase(Component::Weapons::Colony.get_iterator(c_weapons_ptr));
	}

	if (c_jump_drive_ptr != nullptr)
	{
		Component::Jump_Drive::Colony.erase(Component::Jump_Drive::Colony.get_iterator(c_jump_drive_ptr));
	}

	if (c_jump_inhibition_field_ptr != nullptr)
	{
		Component::Jump_Inhibition_Field::Colony.erase(Component::Jump_Inhibition_Field::Colony.get_iterator(c_jump_inhibition_field_ptr));
	}

	if (c_builder_ptr != nullptr)
	{
		Component::ShipBuilder::Colony.erase(Component::ShipBuilder::Colony.get_iterator(c_builder_ptr));
	}

	// Component pointers now dangle. Remove this entity from the live index and colony immediately.
}

// Run one simulation tick through destruction. Draw submission reads the surviving
// state only after the last tick of a frame, including frames that needed no tick.
void Process_ECS()
{
	// Move every entity before resolving impacts and mounts. Camera visibility only affects submission.
	for (auto& system : Component::Star_System::Colony)
	{
		system.Step_Effects();
		system.Step_Particles();
	}
	for (auto it = Entity::Colony.begin(); it != Entity::Colony.end(); ++it) it->Step();
	for (auto& system : Component::Star_System::Colony) system.Step_Ordnance();

	// Newly fired ordnance starts moving next tick. A casualty cannot fire back this tick.
	for (auto& weapons : Component::Weapons::Colony) weapons.Step();

	// Resolve builder loss before erasure, even if a partial hull occupies an earlier colony slot.
	for (auto& builder : Component::ShipBuilder::Colony) builder.Step();

	auto it = Entity::Colony.begin();
	while (it != Entity::Colony.end())
	{
		if (it->c_spacecraft_ptr && it->c_spacecraft_ptr->is_destroyed())
		{
			it->Destroy_Components();
			it->Erase_Components();
			Entity::live_entities_by_id.erase(it->id);
			it = Entity::Colony.erase(it);
		}
		else
		{
			++it;
		}
	}
}

void enqueue_scene()
{
	// Resolve icon sizes for all children before any system reads its drawable list.
	for (auto& drawable : Component::Drawable::Colony) drawable.update_visual_state();
	for (auto& entity : Entity::Colony) entity.Draw();
}
