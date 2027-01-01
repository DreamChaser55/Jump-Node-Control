#pragma once

#include "Engine.h"

class Entity;

// Forward declaration to avoid circular include with ECS.h
namespace Component { class Star_System; }

class Entity_Ref
{
public:
	int64_t id = 0;

	Entity* resolve() const;
	bool is_valid() const { return resolve() != nullptr; }
};

namespace Context_Menu
{
	bool open = false;
	Vector2f screen_px_position{0, 0};
	Vector2d world_position{0, 0};
	optional<Entity_Ref> entity_clicked_on;
}

class Selection final
{
public:
	unordered_set<Entity*> selected_entities_ptrs;

	inline void clear() //deselect all entities
	{
		selected_entities_ptrs.clear();
	}

	inline void deselect(Entity* entity_ptr) //deselect specific entity
	{
		selected_entities_ptrs.erase(entity_ptr);
	}

	inline void deselect(vector<Entity*> entity_ptrs) //deselect multiple entities
	{
		for (Entity* entity_ptr : entity_ptrs)
		{
			selected_entities_ptrs.erase(entity_ptr);
		}
	}

	inline void select(Entity* entity_ptr) //select specific entity
	{
		selected_entities_ptrs.emplace(entity_ptr);
	}

	inline void select(vector<Entity*> entity_ptrs) //select multiple entities
	{
		selected_entities_ptrs.insert(entity_ptrs.begin(), entity_ptrs.end());
	}

	inline bool is_selected(Entity* entity_ptr) const
	{
		return selected_entities_ptrs.count(entity_ptr) == 1;
	}
};
Selection selection;

enum class Weapon_Name
{
	Ravager_Cannon, Stinger_Missile, Winter_King_Beam
};

struct WeaponDefinition
{
	int reload_ticks;
	float damage; // Per impact, or per tick while a beam hits.
};

constexpr WeaponDefinition weapon_definition(Weapon_Name id)
{
	switch (id)
	{
	case Weapon_Name::Ravager_Cannon: return {30, 10.f};
	case Weapon_Name::Stinger_Missile: return {30, 10.f};
	case Weapon_Name::Winter_King_Beam: return {480, 1.f};
	}
	throw std::invalid_argument("Unknown weapon");
}

struct TurretTemplate
{
	string name;
	Weapon_Name weapon_id;
	Vector2d mount_offset_local;
};

namespace Spacecraft_Component_Definition
{
	struct Jump_Drive
	{
		float charge;
		float charge_rate;
		double min_range;
		double max_range;
		bool intersystem;
	};

	struct Engines
	{
		double max_speed;
		double acceleration;
		double max_angular_velocity;
	};

	struct Jump_Inhibition_Field
	{
		double radius;
	};

	struct Constructor
	{
		float construction_speed_multiplier;
	};
}

struct EntityTemplate
{
	string name;

	vector<Vector2d> collision_polygon_local;
	Texture_Atlas_Subrect* icon = nullptr;

	void set_collision_polygon(const vector<Vector2d>& points, Vector2d source_size)
	{
		if (!(source_size.x > 0 && source_size.y > 0) || !std::isfinite(source_size.x) || !std::isfinite(source_size.y))
			throw std::invalid_argument("Collision coordinates need a positive, finite source size");
		collision_polygon_local = CollisionPolygonToSpriteCoords(points, source_size);
	}

	Vector2d scaling;
	variant<Texture_Atlas_Subrect*, Animation> graphics;
	Texture_Atlas_Subrect* glowmap_subrect_ptr = nullptr;

	int crew = 0;
	float max_hull_points = 1000.f;

	vector<TurretTemplate> Turrets;

	optional<Spacecraft_Component_Definition::Engines> engines;
	optional<Spacecraft_Component_Definition::Jump_Drive> jump_drive;
	optional<Spacecraft_Component_Definition::Jump_Inhibition_Field> ji_field;
	optional<Spacecraft_Component_Definition::Constructor> constructor;

};

unordered_map<string, EntityTemplate> entityTemplateMap;

enum class Order_Type
{
	move, move_sublight, jump_intrasystem, jump_intersystem, construct, colonize, attack
};

class Order;

namespace order_data
{
	class move
	{
	public:
		static constexpr Order_Type kind = Order_Type::move;
		Vector2d destination;
		optional<double> distance_before_leg;

		move()
		{}

		move(Vector2d destination_a) :
			destination(destination_a)
		{}

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order);
	};

	class move_sublight
	{
	public:
		static constexpr Order_Type kind = Order_Type::move_sublight;
		Vector2d destination;

		move_sublight()
		{}

		move_sublight(Vector2d destination_a) :
			destination(destination_a)
		{}

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};

	class jump_intrasystem
	{
	public:
		static constexpr Order_Type kind = Order_Type::jump_intrasystem;
		Vector2d destination;
		bool allow_approach = true;

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};

	class jump_intersystem
	{
	public:
		static constexpr Order_Type kind = Order_Type::jump_intersystem;
		Entity* destination_system;

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};

	class construct
	{
	public:
		static constexpr Order_Type kind = Order_Type::construct;
		string entity_template; // The template of the entity to build.
		Vector2d location;
		bool construction_started = false; // Flag to avoid starting construction multiple times

		construct(string template_arg, Vector2d location_arg) :
			entity_template(template_arg),
			location(location_arg)
		{}

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};

	class colonize
	{
	public:
		static constexpr Order_Type kind = Order_Type::colonize;
		int64_t target_massive_body_offset;

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};

	class attack
	{
	public:
		static constexpr Order_Type kind = Order_Type::attack;
		Entity_Ref target;
		Entity_Ref system;
		optional<Vector2d> target_position() const;

		string get_string() const;

		void clear(Entity* parent_entity_arg);

		void execute(Entity* owner, Order& order);

		bool poll(Entity* owner, Order& order) const;
	};
}

string get_order_type_string(Order_Type type)
{
	switch (type)
	{
	case Order_Type::move: return "move";
	case Order_Type::move_sublight: return "move_sublight";
	case Order_Type::jump_intrasystem: return "jump_intrasystem";
	case Order_Type::jump_intersystem: return "jump_intersystem";
	case Order_Type::construct: return "construct";
	case Order_Type::colonize: return "colonize";
	case Order_Type::attack: return "attack";
	}
	return "Unknown";
}

string get_order_state_string(const Order_Status state)
{
	switch (state)
	{
		case Order_Status::Pending: return "Pending";
		case Order_Status::In_Progress: return "In Progress";
		case Order_Status::Finished: return "Finished";
		case Order_Status::Failed: return "Failed";
	}
	return "Unknown";
}

class Order final
{
	inline static uint64_t next_id = 0;
public:
	uint64_t id = ++next_id;
	Order_Status state{Order_Status::Pending};
	using Payload = variant<
		order_data::move,
		order_data::move_sublight,
		order_data::jump_intrasystem,
		order_data::jump_intersystem,
		order_data::construct,
		order_data::colonize,
		order_data::attack
		>;
	Payload data;
	std::vector<Order> Suborders;

	explicit Order(Payload payload) : data(std::move(payload)) {}

	Order_Type type() const
	{
		return std::visit([](const auto& action) { return action.kind; }, data);
	}

	Order& active_leaf()
	{
		return Suborders.empty() ? *this : Suborders.front().active_leaf();
	}

	const Order& active_leaf() const
	{
		return Suborders.empty() ? *this : Suborders.front().active_leaf();
	}

	string get_string() const
	{
		return get_order_type_string(type()) + NEWL +
			std::visit([](const auto& action) { return action.get_string(); }, data) + NEWL +
			"Suborders #: " + to_string(Suborders.size()) + NEWL +
			"State: " + get_order_state_string(state);
	}

	void Delete_Finished_Suborders()
	{
		auto is_suborder_finished = [&](Order& suborder)
		{
			return suborder.state == Order_Status::Finished;
		};

		Suborders.erase(remove_if(Suborders.begin(), Suborders.end(), is_suborder_finished),
							  Suborders.end());

		if (Suborders.empty() == false)
		{
			Suborders.front().Delete_Finished_Suborders();
		}
	}

	void Check_if_finished(Entity* parent_entity_ptr)
	{
		const bool done = std::visit([&](auto& action) { return action.poll(parent_entity_ptr, *this); }, data);
		if (state != Order_Status::Failed) state = done ? Order_Status::Finished : Order_Status::In_Progress;
	}

	void Clear(Entity* owner)
	{
		std::visit([&](auto& action) { action.clear(owner); }, data);
		state = Order_Status::Finished;
	}

	void Execute(Entity* owner)
	{
		state = Order_Status::In_Progress;
		std::visit([&](auto& action) { action.execute(owner, *this); }, data);
	}
};

class Turret;

class Projectile
{
public:
	Sprite_Translatable_Only sprite;
	Entity_Ref origin_entity;
	Entity_Ref target_entity;
	float damage;
	Vector2d velocity;
	float lifetime;
	Light light;
	Component::Star_System* owning_system = nullptr;

	Projectile()
	{}

	Projectile(Entity_Ref origin_entity_arg,
			   Entity_Ref target_entity_arg,
			   float damage_arg,
			   Vector2d& velocity_arg,
			   float lifetime_arg,
			   Color sprite_color_arg,
			   Texture_Atlas_Subrect* texture_subrect_arg,
			   Blend_Mode blending_type_arg,
			   Vector2d position_arg,
			   double rotation_arg,
			   Vector2d scaling_arg,
			   Color light_diffuse_arg,
			   float light_intensity_arg,
			   Component::Star_System* owning_system_arg) :
		sprite(Shader_Lighting_Mode::no_lighting, sprite_color_arg, Draw_Layer::Effects_Higher, texture_subrect_arg, blending_type_arg,
			   position_arg, rotation_arg, scaling_arg),
		origin_entity(origin_entity_arg),
		target_entity(target_entity_arg),
		damage(damage_arg),
		velocity(velocity_arg),
		lifetime(lifetime_arg),
		light(false, light_diffuse_arg, light_intensity_arg, 1.5, position_arg),
		owning_system(owning_system_arg)
	{}


	bool expired = false;
	bool Step(); // return true if projectile needs to be destroyed
	void Enqueue() { sprite.Enqueue(); light.Enqueue(); }

};

class Missile
{
public:
	Sprite sprite;
	Entity_Ref origin_entity;
	Entity_Ref target_entity;
	float damage;
	double speed;
	double turn_rate;
	float lifetime;
	Light light;
	Component::Star_System* owning_system = nullptr;

	Missile()
	{}

	Missile(Entity_Ref origin_entity_arg,
			   Entity_Ref target_entity_arg,
			   float damage_arg,
			   double speed_arg,
			   double turn_rate_arg,
			   float lifetime_arg,
			   Color sprite_color_arg,
			   Texture_Atlas_Subrect* texture_subrect_arg,
			   Blend_Mode blending_type_arg,
			   Vector2d position_arg,
			   double rotation_arg,
			   Vector2d scaling_arg,
			   Color light_diffuse_arg,
			   float light_intensity_arg,
			   Component::Star_System* owning_system_arg) :
		sprite(Shader_Lighting_Mode::no_lighting, sprite_color_arg, Draw_Layer::Effects_Higher, texture_subrect_arg, blending_type_arg,
			   position_arg, rotation_arg, scaling_arg),
		origin_entity(origin_entity_arg),
		target_entity(target_entity_arg),
		damage(damage_arg),
		speed(speed_arg),
		lifetime(lifetime_arg),
		turn_rate(turn_rate_arg),
		light(false, light_diffuse_arg, light_intensity_arg, 1.5, position_arg),
		owning_system(owning_system_arg)
	{}

	bool expired = false;
	bool Step(); // return true if missile needs to be destroyed
	void Enqueue() { sprite.Enqueue(); light.Enqueue(); }
};

class Beam
{
public:
	Sprite sprite;
	Entity_Ref origin_entity;
	Vector2d mount_offset_local;
	Entity_Ref target_entity;
	Vector2f endpoint1_offset;
	Vector2f endpoint2_offset;
	Vector2f current_endpoint_offset;
	float damage;
	float lifetime;
	float remaining_lifetime;
	Light light;
	Sprite_Translatable_Only muzzle_glow;
	Component::Star_System* owning_system = nullptr;

	Beam(Entity& source,
		 Vector2d mount_offset_arg,
		 Entity& target,
		 Vector2f endpoint1_offset_arg,
		 Vector2f endpoint2_offset_arg,
		 float damage_arg,
		 float lifetime_arg,
		 Color light_diffuse_arg,
		 float light_intensity_arg,
		 Color color_arg,
		 Component::Star_System* owning_system_arg);

	Beam()
	{}

	bool expired = false;
	bool Step(); // return true if beam needs to be destroyed
	void Enqueue() { muzzle_glow.Enqueue(); sprite.Enqueue(); light.Enqueue(); }
};

class Turret
{
public:
	
	Weapon_Name weapon_id;
	int reload_timer;
	float hit_points{100};
	Entity* parent_spacecraft_ptr = nullptr;
	Vector2d position_offset_local;
	Entity_Ref target_entity;
	Sprite sprite;

	Turret(Weapon_Name id, Entity* parent_spacecraft_ptr_arg,
		   Vector2d offset_arg, Texture_Atlas_Subrect* sprite_texture_subrect_arg, Vector2d sprite_scaling_arg);
};
