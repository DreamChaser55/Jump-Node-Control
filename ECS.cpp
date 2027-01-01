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
	return point_in_circle(point, sprite.getPosition(), get<double>(radius_or_polygon));
}

// The segment parameter is unchanged by the world-to-hull transform.
static optional<double> polygon_entry(const vector<Vector2d>& polygon, Vector2d p, Vector2d q)
{
	if (polygon.size() < 3) return std::nullopt;
	if (point_in_polygon(polygon, p)) return 0.;
	const auto delta = q - p;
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
		constexpr double tolerance = 8 * std::numeric_limits<double>::epsilon();
		if (t >= -tolerance && t <= 1 + tolerance && u >= -tolerance && u <= 1 + tolerance)
			first = min(first, clamp(t, 0., 1.));
	}
	if (first <= 1) return first;
	return std::nullopt;
}

optional<Vector2d> Component::Collidable::first_hit(Vector2d start, Vector2d end) const
{
	auto& sprite = parent_entity_ptr->c_drawable_ptr->sprite;
	if (auto radius = std::get_if<double>(&radius_or_polygon))
	{
		const auto overlap = segment_circle_interval(start, end, sprite.getPosition(), *radius);
		if (!overlap) return std::nullopt;
		return overlap->first == 1 ? end : start + (end - start) * overlap->first;
	}
	const auto t = polygon_entry(get<vector<Vector2d>>(radius_or_polygon),
		WorldToSpriteCoords(start, sprite), WorldToSpriteCoords(end, sprite));
	if (!t) return std::nullopt;
	return *t == 1 ? end : start + (end - start) * *t;
}

optional<Vector2d> Component::Collidable::first_hit_during_tick(Vector2d start, Vector2d end) const
{
	auto dynamic = parent_entity_ptr->c_dynamic_ptr;
	if (!dynamic || !dynamic->motion) return first_hit(start, end);
	const auto& motion = *dynamic->motion;
	auto& sprite = parent_entity_ptr->c_drawable_ptr->sprite;
	const auto a = start - motion.start;
	const auto b = end - sprite.getPosition();
	if (auto radius = std::get_if<double>(&radius_or_polygon))
	{
		const auto overlap = segment_circle_interval(a, b, {}, *radius);
		if (!overlap) return std::nullopt;
		return start + (end - start) * overlap->first;
	}

	// Translation alone gives a straight relative path. For rotation approximate
	// the curved path with chords spanning at most a quarter degree per step.
	const auto& polygon = get<vector<Vector2d>>(radius_or_polygon);
	const int steps = std::max(1, int(std::ceil(std::abs(motion.turn) / deg_to_rad(.25))));
	auto local = [&](double t) {
		const auto relative = lerp_vectors(a, b, t);
		if (motion.turn == 0) return transform_displacement(relative, sprite.getInverseTransformation());
		const auto rotated = transform_displacement(relative, rotation_2d_rad(-motion.rotation - t * motion.turn));
		return Vector2d{rotated.x / sprite.getScaling().x, rotated.y / sprite.getScaling().y};
	};
	auto p = local(0);
	for (int i = 0; i < steps; ++i)
	{
		const auto q = local(double(i + 1) / steps);
		if (auto entry = polygon_entry(polygon, p, q))
			return start + (end - start) * ((i + *entry) / steps);
		p = q;
	}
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
			vector<Vector2d> vertices = visible_circle_vertices(c_drawable_ptr->sprite.getPosition(), radius);
			Linelist{Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Opaque, vertices}.Enqueue();
		}
	}
}

void Entity::detach_components()
{
	if (c_builder_ptr) c_builder_ptr->cancel();
	if (c_selectable_ptr) c_selectable_ptr->Destroy();
	// The explosion belongs to the old system.
	if (c_spacecraft_ptr) c_spacecraft_ptr->Destroy();
	set_system(nullptr);
}

void Entity::erase_components()
{
	auto erase = []<class T>(T*& component) {
		if (!component) return;
		auto& pool = T::Colony;
		pool.erase(pool.get_iterator(component));
		component = nullptr;
	};
	erase(c_drawable_ptr);
	erase(c_collidable_ptr);
	erase(c_dynamic_ptr);
	erase(c_engines_ptr);
	erase(c_selectable_ptr);
	erase(c_star_system_ptr);
	erase(c_jump_node_ptr);
	erase(c_star_ptr);
	erase(c_planet_ptr);
	erase(c_spacecraft_ptr);
	erase(c_weapons_ptr);
	erase(c_jump_drive_ptr);
	erase(c_jump_inhibition_field_ptr);
	erase(c_builder_ptr);
}

void Entity::remove_destroyed()
{
	auto it = Colony.begin();
	while (it != Colony.end())
	{
		if (!it->c_spacecraft_ptr || !it->c_spacecraft_ptr->is_destroyed())
		{
			++it;
			continue;
		}

		// Unlink while the components are usable. Retire the handle before freeing storage.
		it->detach_components();
		live_entities_by_id.erase(it->id);
		it->erase_components();
		it = Colony.erase(it);
	}
}

// Run one simulation tick through destruction. Draw submission reads the surviving
// state only after the last tick of a frame, including frames that needed no tick.
void simulate_tick()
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

	Entity::remove_destroyed();
}

void enqueue_scene()
{
	// Resolve icon sizes for all children before any system reads its drawable list.
	for (auto& drawable : Component::Drawable::Colony) drawable.update_visual_state();
	for (auto& entity : Entity::Colony) entity.Draw();
}
