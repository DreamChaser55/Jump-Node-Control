#include "../Functions.h"
#include <stdexcept>

#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while (false)

using namespace Component;

// Graphics stay off camera. These tests exercise the simulation without a D3D device.
Entity* make_body(Vector2d position)
{
	auto entity = &*Entity::Colony.emplace();
	Sprite sprite{Shader_Lighting_Mode::no_lighting, Colors::White, Draw_Layer::Spacecrafts,
				  static_cast<Texture_Atlas_Subrect*>(nullptr), Blend_Mode::Alpha, position, 0.0, {20, 20}};
	entity->c_drawable_ptr = &*Drawable::Colony.emplace(entity, sprite);
	return entity;
}

Entity* make_ship(Vector2d position)
{
	auto ship = make_body(position);
	ship->c_spacecraft_ptr = &*Spacecraft::Colony.emplace(ship, 10);
	ship->c_collidable_ptr = &*Collidable::Colony.emplace(ship, 10.0);
	return ship;
}

void beam_lifetime()
{
	auto& beams = Systems.front()->c_star_system_ptr->Beams;
	auto target = make_ship({200, 0});
	auto shooter = make_ship({0, 0});
	auto& weapons = *Weapons::Colony.emplace(shooter);
	shooter->c_weapons_ptr = &weapons;
	weapons.Turrets.emplace_back(Weapon_Type::Beam_emitter, Weapon_Name::Winter_King_Beam, 1.0f,
								 shooter, Vector2d{0, 0}, nullptr, Vector2d{1, 1});
	auto ref = target->get_reference();
	weapons.Attack_Entity(ref);
	shooter->c_spacecraft_ptr->hull_points = 0;
	Process_ECS();
	CHECK(beams.empty());

	shooter = make_ship({0, 0});
	auto source = shooter->get_reference();
	beams.emplace_back(source, Vector2d{0, 0}, ref, Vector2f{0, 0}, Vector2f{0, 0},
					   1.f, 300.f, Colors::Red, 1000.f, Colors::Red, Systems.front()->c_star_system_ptr);
	CHECK(!beams.front().Step());
	CHECK(target->c_spacecraft_ptr->hull_points == 999.f);
	auto orphan = beams.front();
	shooter->c_spacecraft_ptr->hull_points = 0;
	Process_ECS();
	CHECK(beams.empty());
	CHECK(!source.is_valid());
	CHECK(orphan.Step());
	CHECK(target->c_spacecraft_ptr->hull_points == 999.f);
}

void idle_turret()
{
	auto ship = make_ship({300, 0});
	auto& weapons = *Weapons::Colony.emplace(ship);
	ship->c_weapons_ptr = &weapons;
	auto& turret = weapons.Turrets.emplace_back(Weapon_Type::Beam_emitter, Weapon_Name::Winter_King_Beam,
											  1.f, ship, Vector2d{0, 0}, nullptr, Vector2d{1, 1});
	CHECK(turret.target_entity.id == 0 && !turret.target_entity.ptr);
	weapons.Step();
	CHECK(Systems.front()->c_star_system_ptr->Beams.empty());

	auto target = make_ship({400, 0});
	auto ref = target->get_reference();
	weapons.Attack_Entity(ref);
	CHECK(turret.target_entity.resolve() == target);
	weapons.Stop();
	CHECK(!turret.target_entity.is_valid() && turret.target_entity.id == 0);
	weapons.Attack_Entity(ref);
	target->c_spacecraft_ptr->hull_points = 0;
	Process_ECS();
	CHECK(turret.target_entity.id == 0 && !turret.target_entity.ptr);
	CHECK(!ref.is_valid());
}

int main()
{
	screen_resolution = {1280, 720};
	camera.position = {-4 * AU, -4 * AU};
	camera.refresh();
	debug = false;
	Animated_Textures.emplace_back("fixture", Vector2i{4, 1}, 3, 1.f, Vector2i{1, 1});
	Animations.emplace_back(&Animated_Textures.back(), true);
	name_animation_map["redbeamglow"] = name_animation_map["exp_1"] = &Animations.back();
	auto home = make_body({0, 0});
	home->c_star_system_ptr = &*Star_System::Colony.emplace(home, AU);

	beam_lifetime();
	idle_turret();
	std::cout << "Regression tests passed\n";
}
