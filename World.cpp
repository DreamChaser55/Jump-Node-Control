#include "Functions.h"

EntityTemplate make_faustus_template()
{
	EntityTemplate ship;
	ship.name = "GTSC Faustus";
	// The atlas outline spans rows 0 through 421. World dimensions are independent of pixel size.
	ship.set_collision_polygon({
		{64, 206}, {17, 201}, {1, 192}, {3, 105}, {13, 94}, {155, 101},
		{166, 120}, {166, 175}, {174, 174}, {179, 180}, {180, 195}, {199, 195},
		{199, 0}, {256, 0}, {255, 188}, {266, 196}, {278, 196}, {279, 176},
		{293, 167}, {336, 173}, {336, 144}, {550, 140}, {549, 290}, {336, 287},
		{335, 264}, {296, 267}, {278, 259}, {279, 239}, {257, 241}, {254, 421},
		{200, 421}, {198, 240}, {179, 239}, {177, 258}, {166, 259}, {166, 320},
		{153, 332}, {12, 336}, {1, 328}, {1, 239}, {11, 233}, {61, 231}
	}, {556, 422});
	ship.icon = name_texture_atlas_subrect_map.at("icon_cruiser");
	ship.scaling = {556, 442};
	ship.graphics = name_texture_atlas_subrect_map.at("faustus");
	ship.glowmap_subrect_ptr = name_texture_atlas_subrect_map.at("faustus_glow");
	ship.crew = 300;
	ship.jump_drive = Spacecraft_Component_Definition::Jump_Drive{0.f, 20.f / 60.f, 1000., system_radius / 5., true};
	ship.engines = Spacecraft_Component_Definition::Engines{2., 0.1, deg_to_rad(2)};
	ship.ji_field = Spacecraft_Component_Definition::Jump_Inhibition_Field{1500.};
	ship.builder = Spacecraft_Component_Definition::ShipBuilder{1.f};
	ship.Turrets = {
		{"turret1MD", WeaponId::Ravager_Cannon, {0.3, 0.05}},
		{"turret2MD", WeaponId::Ravager_Cannon, {0.3, -0.05}},
		{"turret3ML", WeaponId::Stinger_Missile, {0.2, 0.0}},
		{"turret4BE", WeaponId::Winter_King_Beam, {-0.2, 0.0}}
	};
	return ship;
}

void spawn_spacecraft_grid(Vector2d position, int spawn_num)
{
	const auto& design = entityTemplateMap.at("GTSC Faustus");
	for (int i = 0; i < spawn_num; ++i)
		for (int j = 0; j < spawn_num; ++j)
		{
			// Only the central grid ship starts with an active inhibitor.
			const auto start = i == 5 && j == 5 ? ShipStart::Ready : ShipStart::ReadyWithoutInhibitor;
			create_spacecraft(design, position + Vector2d{1000. * i, 1000. * j}, start,
				"USS Marha " + to_string(i) + to_string(j));
		}
}

void spawn_spacecraft()
{
	spawn_spacecraft_grid(Systems[0]->c_drawable_ptr->sprite.getPosition() + Vector2d(system_radius/5, system_radius/5), 10);
}

void SpawnEntities()
{
	std::cout << NEWL + "Spawning entities: " + NEWL;

	double gal_size = system_radius * 4.5 * sqrt(max(num_of_systems, 5));
	galaxy_size.x = gal_size;
	galaxy_size.y = gal_size;

	spawn_systems();
	spawn_celestial_bodies();
	spawn_spacecraft();

}

string name_system(bool unique)
{
	if (greek_letter_names.empty() || constellations.empty())
		throw std::runtime_error("No system names in stars.json");
	const auto first = get_random_int_in_range<size_t>(world_random, 0, greek_letter_names.size() - 1);
	const auto second = get_random_int_in_range<size_t>(world_random, 0, constellations.size() - 1);
	if (!unique) return greek_letter_names[first] + " " + constellations[second];

	unordered_set<string> used;
	for (auto system : Systems)
		if (system->c_selectable_ptr) used.insert(system->c_selectable_ptr->name);
	for (size_t i = 0; i < greek_letter_names.size(); ++i)
		for (size_t j = 0; j < constellations.size(); ++j)
		{
			auto candidate = greek_letter_names[(first + i) % greek_letter_names.size()] + " " +
				constellations[(second + j) % constellations.size()];
			if (!used.contains(candidate)) return candidate;
		}
	throw std::runtime_error("All unique system names in stars.json are in use");
}

Entity* create_jump_node(Entity& system)
{
	const double radius = system.c_star_system_ptr->radius;
	const auto position = random_point_inside_circle(system.c_drawable_ptr->sprite.getPosition(), radius, radius / 20);
	auto* node = &*Entity::Colony.emplace();
	node->c_drawable_ptr = &*Component::Drawable::Colony.emplace(node,
		Sprite{Shader_Lighting_Mode::no_lighting, {0.25f, 0.25f, 0.25f, 1.0f}, Draw_Layer::Background_and_Universe,
			*name_animation_map.at("warpmap"), Blend_Mode::Additive, position, 0, Vector2d(jump_node_radius, jump_node_radius)},
		Icon{Colors::Green, Draw_Layer::Background_and_Universe, Blend_Mode::Additive,
			name_texture_atlas_subrect_map.at("icon_node"), Vector2d(20, 20)});
	node->c_collidable_ptr = &*Component::Collidable::Colony.emplace(node, jump_node_radius);
	node->c_selectable_ptr = &*Component::Selectable::Colony.emplace(node, "Jump Node");
	node->c_jump_node_ptr = &*Component::Jump_Node::Colony.emplace(node, 100);
	node->c_jump_inhibition_field_ptr = &*Component::Jump_Inhibition_Field::Colony.emplace(node, 5000.0, true);
	node->set_system(&system);
	return node;
}

void create_jump_lane(Entity* origin, Entity* destination)
{
	if (!origin || !destination || !origin->c_star_system_ptr || !destination->c_star_system_ptr ||
		origin == destination || find_jump_node(origin, destination)) return;

	auto* from = create_jump_node(*origin);
	auto* to = create_jump_node(*destination);
	from->c_jump_node_ptr->destination_node_ptr = to;
	to->c_jump_node_ptr->destination_node_ptr = from;
	jump_node_lines.vertices.push_back(from->c_drawable_ptr->sprite.getPosition());
	jump_node_lines.vertices.push_back(to->c_drawable_ptr->sprite.getPosition());
}

SystemPlacement place_system()
{
	const double x = galaxy_size.x / 2 - min_system_spacing;
	const double y = galaxy_size.y / 2 - min_system_spacing;
	for (int attempt = 0; attempt < 256 && x > 0 && y > 0; ++attempt)
	{
		auto candidate = nearest_systems({get_random_real_in_range(world_random, -x, x),
			get_random_real_in_range(world_random, -y, y)});
		if (!candidate.nearest || (candidate.nearest_squared >= min_system_spacing * min_system_spacing &&
			candidate.nearest_squared <= max_lane_length * max_lane_length)) return candidate;
	}

	// Extending east from the rightmost system guarantees both clearance and a reachable lane.
	Vector2d position{0, 0};
	if (!Systems.empty())
	{
		position = Systems.front()->c_drawable_ptr->sprite.getPosition();
		for (auto system : Systems)
		{
			const auto center = system->c_drawable_ptr->sprite.getPosition();
			if (center.x > position.x) position = center;
		}
		position.x += min_system_spacing + 1.;
	}
	galaxy_size.x = max(galaxy_size.x, 2 * (std::abs(position.x) + min_system_spacing));
	galaxy_size.y = max(galaxy_size.y, 2 * (std::abs(position.y) + min_system_spacing));
	return nearest_systems(position);
}

void spawn_systems()
{
	for (int i = 0; i < num_of_systems; ++i)
	{
		const auto placement = place_system();
		const auto generated_pos = placement.position;
		auto entity_it = Entity::Colony.emplace();
		entity_it->c_drawable_ptr =
			&*Component::Drawable::Colony.emplace(&*entity_it,
													Sprite{Shader_Lighting_Mode::no_lighting, Color(0.0f, 0.5f, 1.0f, 1.0f), Draw_Layer::Background_and_Universe,
													name_texture_atlas_subrect_map.at("hex"), Blend_Mode::Alpha,
													generated_pos, 0.0, Vector2d(2.1 * meters_per_au, 2.1 * meters_per_au * 1.15445321307779)});
		entity_it->c_collidable_ptr =
			&*Component::Collidable::Colony.emplace(&*entity_it,
													collision_square);
		entity_it->c_selectable_ptr =
			&*Component::Selectable::Colony.emplace(&*entity_it,
													name_system(false));
		entity_it->c_star_system_ptr =
			&*Component::Star_System::Colony.emplace(&*entity_it,
													meters_per_au);

		if (placement.nearest) create_jump_lane(&*entity_it, placement.nearest);
		if (placement.second && placement.second_squared < max_lane_length * max_lane_length &&
			get_random_real_in_range(world_random, 0.f, 1.f) < 0.333f)
			create_jump_lane(&*entity_it, placement.second);
	}
}

void spawn_celestial_bodies()
{
	for (Entity* system_entity_ptr : Systems)
	{
		Vector2d system_center_pos = system_entity_ptr->c_drawable_ptr->sprite.getPosition();

		int num_stars = 1;
		for (int i = 0; i < num_stars; ++i)
		{
			auto star_entity = Entity::Colony.emplace();
			star_entity->c_drawable_ptr = &*Component::Drawable::Colony.emplace(&*star_entity,
																				Sprite{Shader_Lighting_Mode::normal_lighting, Colors::White, Draw_Layer::Background_and_Universe,
																				name_texture_atlas_subrect_map.at("star_yellow"), Blend_Mode::Alpha,
																				system_center_pos, 0, Vector2d(695700000.0 * 2.0, 695700000.0 * 2.0)},
																				Icon{Colors::Green, Draw_Layer::Background_and_Universe, Blend_Mode::Additive, name_texture_atlas_subrect_map.at("icon_planet"),
																				Vector2d(20, 20)});
			star_entity->c_collidable_ptr = &*Component::Collidable::Colony.emplace(&*star_entity,
																				collision_square);
			star_entity->c_selectable_ptr = &*Component::Selectable::Colony.emplace(&*star_entity,
																					"Star");
			star_entity->c_star_ptr = &*Component::Star::Colony.emplace(&*star_entity,
																		Light{false,  Color(1.0f, 1.0f, 1.0f), meters_per_au * 80'000.0f, 1.5f, system_center_pos});
			star_entity->set_system(system_entity_ptr);
		}

		int num_planets = get_random_int_in_range(world_random, 0, 10);
		for (int i = 0; i < num_planets; ++i)
		{
			auto planet_pos = random_point_inside_circle(system_center_pos, system_entity_ptr->c_star_system_ptr->radius, system_entity_ptr->c_star_system_ptr->radius / 20);

			auto planet_entity = Entity::Colony.emplace();
			planet_entity->c_drawable_ptr = &*Component::Drawable::Colony.emplace(&*planet_entity,
																				  Sprite{Shader_Lighting_Mode::normal_lighting, Colors::White, Draw_Layer::Background_and_Universe,
																				  name_texture_atlas_subrect_map.at("planet"), Blend_Mode::Alpha,
																				  planet_pos, 0, Vector2d(20000000.0, 20000000.0)},
																				  Icon{Colors::Green, Draw_Layer::Background_and_Universe, Blend_Mode::Additive, name_texture_atlas_subrect_map.at("icon_planet"),
																				  Vector2d(20, 20)});
			planet_entity->c_collidable_ptr = &*Component::Collidable::Colony.emplace(&*planet_entity,
																					collision_square);
			planet_entity->c_selectable_ptr = &*Component::Selectable::Colony.emplace(&*planet_entity,
																					"Planet");
			planet_entity->c_planet_ptr = &*Component::Planet::Colony.emplace(&*planet_entity, 0);

			planet_entity->set_system(system_entity_ptr);
		}
	}
}
