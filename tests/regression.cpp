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
	beams.emplace_back(*shooter, Vector2d{0, 0}, *target, Vector2f{0, 0}, Vector2f{0, 0},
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
	CHECK(turret.target_entity.id == 0);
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
	CHECK(turret.target_entity.id == 0);
	CHECK(!ref.is_valid());
}

Entity* make_builder()
{
	auto ship = make_ship({500, 0});
	ship->c_constructor_ptr = &*Constructor::Colony.emplace(ship);
	return ship;
}

void lost_build_target()
{
	auto builder = make_builder();
	auto hull = make_ship({600, 0});
	hull->c_spacecraft_ptr->under_construction = true;
	auto ref = hull->get_reference();
	builder->c_constructor_ptr->build_target = ref;
	Context_Menu::open = true;
	Context_Menu::entity_clicked_on = ref;
	order_data::attack queued{ref};
	CHECK(queued.target_position().has_value());
	CHECK(resolve_menu_target() == hull);
	hull->c_spacecraft_ptr->hull_points = 0;
	Process_ECS();
	auto replacement = make_ship({600, 0});
	replacement->c_spacecraft_ptr->hull_points = 25.f;
	CHECK(!ref.resolve());
	CHECK(!queued.target_position().has_value());
	CHECK(!resolve_menu_target() && !Context_Menu::open && !Context_Menu::entity_clicked_on);
	builder->c_constructor_ptr->Step();
	CHECK(!builder->c_constructor_ptr->build_target.resolve());
	CHECK(replacement->c_spacecraft_ptr->hull_points == 25.f);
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
	lost_build_target();
	std::cout << "Regression tests passed\n";
}
