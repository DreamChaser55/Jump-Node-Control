#pragma once

#include <cmath>
#include <deque>
#include <limits>
#include <optional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include <plf_colony/plf_colony.h>
#include "Classes.h"

using plf::colony;

extern vector<Entity*> Systems;

class Component_Base
{
public:
	Entity* parent_entity_ptr;

	Component_Base(Entity* parent_entity_ptr_arg) :
		parent_entity_ptr(parent_entity_ptr_arg)
	{}
};

namespace Component
{
	class Drawable : public Component_Base
	{
	public:
		Sprite sprite;
		optional<Icon> icon;
		Active_Sprite active_sprite = Active_Sprite::Normal;
		Entity* in_system_ptr = nullptr;

		Drawable(Entity* parent_entity_ptr_arg,
				 Sprite sprite_arg,
				 optional<Icon> icon_arg = std::nullopt);

		void advance_animation();
		void update_visual_state();
		void enqueue_sprite();

		static colony<Drawable> Colony;
	};

	class Collidable : public Component_Base
	{
	public:
		variant<double, vector<Vector2d>> radius_or_polygon;

		Collidable(Entity* parent_entity_ptr_arg,
				   variant<double, vector<Vector2d>> radius_or_polygon_arg) :
			Component_Base(parent_entity_ptr_arg),
			radius_or_polygon(std::move(radius_or_polygon_arg))
		{}

		bool point_collides(Vector2d point) const;
		optional<Vector2d> first_hit(Vector2d start, Vector2d end) const;
		optional<Vector2d> first_hit_during_tick(Vector2d start, Vector2d end) const;

		static colony<Collidable> Colony;
	};

	class Dynamic : public Component_Base
	{
	public:
		Vector2d velocity;
		double angular_velocity;
		// Record the actual pose before integration. Engines may change velocity
		// before ordnance runs, and jumps invalidate the continuous path.
		struct Motion { Vector2d start; double rotation, turn; };
		optional<Motion> motion;

		Dynamic(Entity* parent_entity_ptr_arg,
				Vector2d velocity_arg,
				double angular_velocity_arg) :
			Component_Base(parent_entity_ptr_arg),
			velocity(velocity_arg),
			angular_velocity(angular_velocity_arg)
		{}

		void Step();

		static colony<Dynamic> Colony;
	};

	class Engines : public Component_Base
	{
	public:
		optional<Vector2d> destination;
		double max_speed;
		double acceleration;
		double max_angular_velocity;

		Engines(Entity* parent_entity_ptr_arg,
				double max_speed_arg,
				double acceleration_arg,
				double max_angular_speed_arg) :
			Component_Base(parent_entity_ptr_arg),
			max_speed(max_speed_arg),
			acceleration(acceleration_arg),
			max_angular_velocity(max_angular_speed_arg)
		{}

		void Step();

		void Draw();
		void Stop();

		double arrival_tolerance() const { return max_speed * 0.5; }

		static colony<Engines> Colony;
	};

	class Weapons : public Component_Base
	{
	public:
		vector<Turret> Turrets;

		Weapons(Entity* parent_entity_ptr_arg) :
			Component_Base(parent_entity_ptr_arg)
		{}

		void Step();

		void Attack_Entity(EntityHandle& entity_ref);

		void Stop();

		static colony<Weapons> Colony;
	};

	class Selectable : public Component_Base
	{
	public:
		string name;

		Selectable(Entity* parent_entity_ptr_arg,
				   string name_arg) :
			Component_Base(parent_entity_ptr_arg),
			name(name_arg)
		{}

		void Draw_Sidebar_Info();

		void Draw_Selection_Brackets();

		void Destroy();

		static colony<Selectable> Colony;
	};

	class Star_System : public Component_Base
	{
	public:
		double radius;

		vector<Entity*> drawable_entity_ptrs;
		vector<Entity*> star_entity_ptrs;
		vector<Entity*> planet_entity_ptrs;
		vector<Entity*> jump_node_entity_ptrs;
		vector<Entity*> spacecraft_entity_ptrs;
		vector<Entity*> jump_inhibition_entity_ptrs;

		vector<Particle> Particles;
		vector<Effect> Effects;

		vector<Projectile> Projectiles;
		vector<Missile> Missiles;
		vector<Beam> Beams;

		Star_System(Entity* parent_entity_ptr_arg,
					double radius_arg);

		void EnqueueVisible();

		void Step_Particles();
		void Draw_Particles();

		void Step_Effects();
		void Draw_Effects();

		void Step_Ordnance();
		void Draw_Ordnance();

		static colony<Star_System> Colony;
	};

	class Jump_Node : public Component_Base
	{
	public:
		float stability;
		Entity* destination_node_ptr = nullptr;

		Jump_Node(Entity* parent_entity_ptr_arg,
				  float stability_arg) :
			Component_Base(parent_entity_ptr_arg),
			stability(stability_arg)
		{}

		static colony<Jump_Node> Colony;
	};

	class Star : public Component_Base
	{
	public:
		Light light;

		Star(Entity* parent_entity_ptr_arg,
			 Light light_arg) :
			Component_Base(parent_entity_ptr_arg),
			light(light_arg)
		{}

		static colony<Star> Colony;
	};

	class Planet : public Component_Base
	{
	public:
		uint64_t population;

		Planet(Entity* parent_entity_ptr_arg,
			   uint64_t population_arg) :
			Component_Base(parent_entity_ptr_arg),
			population(population_arg)
		{}

		static colony<Planet> Colony;
	};

	class Spacecraft : public Component_Base
	{
	public:
		int crew = 0;
		float hull_points = 1000.0f;
		float max_hull_points = 1000.0f;
		bool under_construction = false;
		float construction_progress = 0;
		bool operational() const { return !under_construction && !is_destroyed(); }
		const std::deque<Order>& orders() const { return queue; }
		void enqueue(Order::Payload payload) { queue.emplace_back(std::move(payload)); }

		Spacecraft(Entity* parent_entity_ptr_arg,
				   int crew_arg);

		void Clear_Orders();

		void Process_orders();

		bool is_destroyed() const;

		void Destroy();

		static colony<Spacecraft> Colony;

	private:
		std::deque<Order> queue;
	};

	class Jump_Drive : public Component_Base
	{
	public:
		float charge;
		float charge_rate;
		double min_range;
		double max_range;
		bool intersystem;

		variant<nullptr_t, Vector2d, Entity*> destination;

		static bool valid_range(double minimum, double maximum)
		{
			return minimum >= 0 && minimum < maximum && std::isfinite(maximum);
		}

		bool can_charge() const
		{
			return std::isfinite(charge) && std::isfinite(charge_rate) &&
				(charge >= 100.f || charge + charge_rate > charge);
		}

		Jump_Drive(Entity* parent_entity_ptr_arg,
							   float charge_arg,
							   float charge_rate_arg,
							   double min_range_arg,
							   double max_range_arg,
				   bool intersystem_arg);

		void Step();

		static colony<Jump_Drive> Colony;
	};

	class Jump_Inhibition_Field : public Component_Base
	{
	public:
		double radius;
		bool active = true;

		Jump_Inhibition_Field(Entity* parent_entity_ptr_arg,
				   double radius_arg,
				   bool active_arg);

		void Draw();

		void Destroy();

		static colony<Jump_Inhibition_Field> Colony;
	};

	class ShipBuilder : public Component_Base
	{
	public:
		EntityHandle build_target;
		float construction_speed_multiplier = 1.0f;

		ShipBuilder(Entity* parent_entity_ptr_arg) :
			Component_Base(parent_entity_ptr_arg)
		{}

		bool Build(const string& entity_template_arg, Vector2d location);
		void cancel();

		void Step();

		static colony<ShipBuilder> Colony;
	};
}

class Entity final
{
public:
	static int64_t id_counter;
	int64_t id;

	Component::Drawable*				c_drawable_ptr				= nullptr;
	Component::Collidable*				c_collidable_ptr			= nullptr;
	Component::Dynamic*					c_dynamic_ptr				= nullptr;
	Component::Engines*					c_engines_ptr				= nullptr;
	Component::Selectable*				c_selectable_ptr			= nullptr;
	Component::Star_System*				c_star_system_ptr			= nullptr;
	Component::Jump_Node*				c_jump_node_ptr				= nullptr;
	Component::Star*					c_star_ptr					= nullptr;
	Component::Planet*					c_planet_ptr				= nullptr;
	Component::Spacecraft*				c_spacecraft_ptr			= nullptr;
	Component::Weapons*					c_weapons_ptr				= nullptr;
	Component::Jump_Drive*				c_jump_drive_ptr		    = nullptr;
	Component::Jump_Inhibition_Field*	c_jump_inhibition_field_ptr	= nullptr;
	Component::ShipBuilder*				c_builder_ptr			= nullptr;

	Entity() :
		id(++id_counter)
	{
		live_entities_by_id.emplace(id, this);
	}

	EntityHandle get_reference()
	{
		return EntityHandle{id};
	}

	void Step();
	void Draw();

	void set_system(Entity* destination);

	static colony<Entity> Colony;
	static unordered_map<int64_t, Entity*> live_entities_by_id;

private:
	friend void simulate_tick();
	static void remove_destroyed();
	void detach_components();
	void erase_components();
};

struct SystemPlacement
{
	Vector2d position;
	Entity* nearest = nullptr;
	Entity* second = nullptr;
	double nearest_squared = std::numeric_limits<double>::infinity();
	double second_squared = std::numeric_limits<double>::infinity();
};

enum class SystemScope { All, ContainingPoint };

enum class ShipStart { UnderConstruction, Ready, ReadyWithoutInhibitor };

void draw_order_treenode(const Order& order);
SystemPlacement nearest_systems(Vector2d position, SystemScope scope = SystemScope::All);
Entity* find_system_at(Vector2d position);
Entity* combat_target(Entity* source, EntityHandle reference, const Component::Star_System* launch_system = nullptr);
Entity* inhibiting_field_at(const Entity& ship, Vector2d position);
optional<Vector2d> uninhibited_approach(const Entity& ship, Vector2d start, Vector2d goal);
Entity* linked_system(Entity* node);
Entity* find_jump_node(Entity* origin, Entity* target);
Entity* create_spacecraft(const EntityTemplate& entity_template, Vector2d location, ShipStart start, const string& name = {});
void simulate_tick();
void enqueue_scene();
