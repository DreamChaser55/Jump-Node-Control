#include "Functions.h"

#include "Navigation.h"

string order_data::move::get_string() const
{
	return "Destination: " + format("{:.1f}", destination.x) + " | " + format("{:.1f}", destination.y);
}

void order_data::move::clear(Entity*)
{
	// Only leaf orders own engine or drive destinations.
}

optional<vector<Entity*>> find_route(Entity* origin, Entity* destination)
{
	if (!origin || !destination || !origin->c_star_system_ptr || !destination->c_star_system_ptr)
		return std::nullopt;

	return shortest_route(origin, destination, [](Entity* system, auto visit) {
		for (Entity* node : system->c_star_system_ptr->jump_node_entity_ptrs)
			if (auto next = linked_system(node); next && next->c_star_system_ptr) visit(next);
	});
}

bool can_move_sublight(const Entity& ship)
{
	auto engines = ship.c_engines_ptr;
	return ship.c_dynamic_ptr && engines && engines->max_speed > 0 && engines->acceleration > 0;
}

bool has_arrived(const Entity& ship, Vector2d destination)
{
	double tolerance = ship.c_engines_ptr ? ship.c_engines_ptr->arrival_tolerance() : 0.0;
	return point_distance(destination, ship.c_drawable_ptr->sprite.getPosition()) <= tolerance;
}

bool can_move_to(const Entity& ship, Vector2d goal, vector<Entity*>* planned_route = nullptr)
{
	if (!ship.c_spacecraft_ptr || !ship.c_spacecraft_ptr->operational() || !ship.c_drawable_ptr) return false;
	auto origin = ship.c_drawable_ptr->in_system_ptr;
	auto system = find_system_at(goal);
	if (!origin || !system) return false;

	const auto drive = ship.c_jump_drive_ptr;
	if (system != origin)
	{
		// Nodes have inhibition fields. Ships must be able to approach them by sublight.
		if (!can_move_sublight(ship) || !drive || !drive->intersystem || !drive->can_charge()) return false;
		auto route = find_route(origin, system);
		if (!route) return false;
		if (planned_route) *planned_route = std::move(*route);
		return true;
	}

	if (can_move_sublight(ship) || has_arrived(ship, goal)) return true;
	const auto start = ship.c_drawable_ptr->sprite.getPosition();
	const double distance = point_distance(start, goal);
	return drive && drive->can_charge() && drive->valid_range(drive->min_range, drive->max_range) &&
		distance >= drive->min_range && distance <= drive->max_range &&
		!inhibiting_field_at(ship, start) && !inhibiting_field_at(ship, goal);
}

bool issue_move(Entity& ship, Vector2d goal, bool append)
{
	if (!can_move_to(ship, goal)) return false;
	if (!append) ship.c_spacecraft_ptr->Clear_Orders();
	ship.c_spacecraft_ptr->enqueue(order_data::move{goal});
	return true;
}

void fail_move(Order& order)
{
	order.state = Order_Status::Failed;
}

void order_data::move::execute(Entity* ship, Order& order)
{
	vector<Entity*> route;
	if (!can_move_to(*ship, destination, &route)) return fail_move(order);
	auto system = ship->c_drawable_ptr->in_system_ptr;
	auto& children = order.Suborders;
	if (!route.empty())
	{
		for (Entity* next : route)
		{
			auto node = find_jump_node(system, next);
			if (!node) return fail_move(order);
			children.emplace_back(move{node->c_drawable_ptr->sprite.getPosition()});
			children.emplace_back(jump_intersystem{next});
			system = next;
		}
		children.emplace_back(move{destination});
		return;
	}

	if (has_arrived(*ship, destination)) return;
	const auto start = ship->c_drawable_ptr->sprite.getPosition();
	const auto distance = point_distance(start, destination);
	auto drive = ship->c_jump_drive_ptr;
	if (!drive || !drive->can_charge() || !drive->valid_range(drive->min_range, drive->max_range) ||
		distance < drive->min_range)
	{
		children.emplace_back(move_sublight{destination});
	}
	else if (distance > drive->max_range)
	{
		auto waypoint = next_jump_waypoint(start, destination, drive->max_range);
		if (!waypoint) return fail_move(order);
		distance_before_leg = distance;
		children.emplace_back(move{*waypoint});
	}
	else if (Entity* field = inhibiting_field_at(*ship, start))
	{
		// Reverse the approach calculation to leave the field towards the goal.
		auto escape = jump_approach_point(destination, start,
			field->c_drawable_ptr->sprite.getPosition(), field->c_jump_inhibition_field_ptr->radius);
		if (escape && point_distance(*escape, destination) > drive->min_range)
		{
			distance_before_leg = distance;
			children.emplace_back(move_sublight{*escape});
		}
		else
			children.emplace_back(move_sublight{destination});
	}
	else
		children.emplace_back(jump_intrasystem{destination});
}

bool order_data::move::poll(Entity* ship, Order& order)
{
	if (has_arrived(*ship, destination)) return true;
	double remaining = point_distance(destination, ship->c_drawable_ptr->sprite.getPosition());
	if (!distance_before_leg || remaining >= *distance_before_leg)
	{
		fail_move(order);
		return false;
	}
	distance_before_leg.reset();
	execute(ship, order);
	return false;
}

string order_data::jump_intrasystem::get_string() const
{
	return "Destination: " + format("{:.10f}", destination.x) + " | " + format("{:.10f}", destination.y);
}

void order_data::jump_intrasystem::clear(Entity* parent_entity_arg)
{
	if (auto drive = parent_entity_arg->c_jump_drive_ptr) drive->destination = nullptr;
}

void order_data::jump_intrasystem::execute(Entity* parent_entity_arg, Order& order)
{
	auto drive = parent_entity_arg->c_jump_drive_ptr;
	if (!drive || !drive->can_charge() || !can_move_to(*parent_entity_arg, destination) ||
		find_system_at(destination) != parent_entity_arg->c_drawable_ptr->in_system_ptr)
		return fail_move(order);
	drive->destination = destination;
}

bool order_data::jump_intrasystem::poll(Entity* ship, Order& order) const
{
	if (!ship->c_jump_drive_ptr)
	{
		fail_move(order);
		return false;
	}
	auto& drive = *ship->c_jump_drive_ptr;
	if (!holds_alternative<std::nullptr_t>(drive.destination)) return false;

	const auto start = ship->c_drawable_ptr->sprite.getPosition();
	if (has_arrived(*ship, destination)) return true;
	if (!can_move_sublight(*ship) || find_system_at(destination) != ship->c_drawable_ptr->in_system_ptr)
	{
		fail_move(order);
		return false;
	}

	auto& children = order.Suborders;
	Entity* field = inhibiting_field_at(*ship, destination);
	if (field && allow_approach && !inhibiting_field_at(*ship, start))
	{
		auto approach = jump_approach_point(start, destination, field->c_drawable_ptr->sprite.getPosition(),
										   field->c_jump_inhibition_field_ptr->radius);
		if (approach && point_distance(start, *approach) > drive.min_range)
			children.emplace_back(order_data::jump_intrasystem{*approach, false});
	}
	// A second field can block the approach. Never recursively retry that jump.
	children.emplace_back(order_data::move_sublight{destination});
	return false;
}

string order_data::jump_intersystem::get_string() const
{
	if (!destination_system || !destination_system->c_selectable_ptr) return "Destination system unavailable";
	return "Destination system: " + destination_system->c_selectable_ptr->name;
}

void order_data::jump_intersystem::clear(Entity* parent_entity_arg)
{
	if (auto drive = parent_entity_arg->c_jump_drive_ptr) drive->destination = nullptr;
}

void order_data::jump_intersystem::execute(Entity* ship, Order& order)
{
	auto drive = ship->c_jump_drive_ptr;
	if (!drive || !drive->intersystem || !drive->can_charge() ||
		!find_jump_node(ship->c_drawable_ptr->in_system_ptr, destination_system))
		return fail_move(order);
	drive->destination = destination_system;
}

bool order_data::jump_intersystem::poll(Entity* ship, Order& order) const
{
	auto drive = ship->c_jump_drive_ptr;
	if (drive && !holds_alternative<std::nullptr_t>(drive->destination)) return false;
	if (ship->c_drawable_ptr->in_system_ptr == destination_system) return true;
	fail_move(order);
	return false;
}

void order_data::colonize::execute(Entity*, Order& order)
{
	order.state = Order_Status::Failed;
}

string order_data::construct::get_string() const
{
	string location_str_x = format("{:.1f}", location.x);
	string location_str_y = format("{:.1f}", location.y);
	return "Constructing: " + entity_template + " at:" + NEWL + location_str_x + " | " + location_str_y;
}

void order_data::construct::execute(Entity* parent_entity_arg, Order& order)
{
	if (construction_started) return;
	auto builder = parent_entity_arg->c_builder_ptr;
	construction_started = builder && builder->Build(entity_template, location);
	if (!construction_started) std::cout << "Construction request rejected.\n";
}

bool order_data::construct::poll(Entity* parent_entity_arg, Order& order) const
{
	auto builder = parent_entity_arg->c_builder_ptr;
	if (!construction_started || !builder) return true;
	// The hull owns the completion flag. Losing the hull also ends this command.
	Entity* target = builder->build_target.resolve();
	return !target || !target->c_spacecraft_ptr->under_construction;
}

void order_data::construct::clear(Entity* parent_entity_arg)
{
	if (auto builder = parent_entity_arg->c_builder_ptr; construction_started && builder)
	{
		builder->cancel();
	}
}

string order_data::move_sublight::get_string() const
{
	return "Destination: " + format("{:.1f}", destination.x) + " | " + format("{:.1f}", destination.y);
}

void order_data::move_sublight::clear(Entity* ship)
{
	if (ship->c_engines_ptr && ship->c_dynamic_ptr) ship->c_engines_ptr->Stop();
}

void order_data::move_sublight::execute(Entity* ship, Order& order)
{
	if (!can_move_sublight(*ship) || !ship->c_drawable_ptr->in_system_ptr ||
		find_system_at(destination) != ship->c_drawable_ptr->in_system_ptr)
		return fail_move(order);
	ship->c_engines_ptr->destination = destination;
}

bool order_data::move_sublight::poll(Entity* ship, Order& order) const
{
	if (can_move_sublight(*ship) && ship->c_engines_ptr->destination) return false;
	if (has_arrived(*ship, destination)) return true;
	fail_move(order);
	return false;
}

bool issue_attack(Entity& ship, Entity& target, bool append)
{
	auto reference = target.get_reference();
	if (!ship.c_weapons_ptr || !combat_target(&ship, reference)) return false;
	if (!append) ship.c_spacecraft_ptr->Clear_Orders();
	auto system = ship.c_drawable_ptr->in_system_ptr->get_reference();
	ship.c_spacecraft_ptr->enqueue(order_data::attack{reference, system});
	return true;
}

optional<Vector2d> order_data::attack::target_position() const
{
	auto entity = target.resolve();
	if (!entity || !entity->c_drawable_ptr) return std::nullopt;
	if (system.id && entity->c_drawable_ptr->in_system_ptr != system.resolve()) return std::nullopt;
	return entity->c_drawable_ptr->sprite.getPosition();
}

string order_data::attack::get_string() const
{
	return "Attack ship " + to_string(target.id);
}

void order_data::attack::clear(Entity* ship)
{
	if (ship->c_weapons_ptr) ship->c_weapons_ptr->Stop();
}

void order_data::attack::execute(Entity* ship, Order& order)
{
	if (poll(ship, order))
	{
		order.state = Order_Status::Failed;
		return;
	}
	ship->c_weapons_ptr->Attack_Entity(target);
}

bool order_data::attack::poll(Entity* ship, Order& order) const
{
	if (ship->c_weapons_ptr && combat_target(ship, target) &&
		(!system.id || system.resolve() == ship->c_drawable_ptr->in_system_ptr)) return false;
	if (ship->c_weapons_ptr) ship->c_weapons_ptr->Stop();
	return true;
}
