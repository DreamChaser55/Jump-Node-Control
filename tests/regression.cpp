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

void construction_sites()
{
	auto ship = make_builder();
	auto builder = ship->c_constructor_ptr;
	EntityTemplate hull{};
	hull.scaling = {20, 20};
	hull.ji_field = Spacecraft_Component_Definition::Jump_Inhibition_Field{1500};
	entityTemplateMap["fixture"] = hull;

	size_t count = Entity::Colony.size();
	Vector2d outside{AU + 1, 0};
	selection.select(ship);
	keyboard.Key_B.key_event = Key_Event::Pressed;
	mouse.world_position = outside;
	Process_Keyboard_Input();
	keyboard.Key_B.key_event = Key_Event::None;
	selection.clear();
	CHECK(ship->c_spacecraft_ptr->Orders.empty());
	order_data::construct queued{"fixture", outside};
	queued.execute(ship);
	CHECK(queued.is_finished(ship));
	CHECK(!builder->build_target.resolve());
	CHECK(Entity::Colony.size() == count);
	CHECK(builder->Build("fixture", {AU, 0}));
	CHECK(Entity::Colony.size() == count + 1);
	CHECK(builder->build_target.resolve()->c_drawable_ptr->in_system_ptr == Systems.front());
}

void bounded_jump_plan()
{
	auto builder = make_builder()->c_constructor_ptr;
	auto& hull = entityTemplateMap["traveler"];
	hull.scaling = {20, 20};
	hull.jump_drive = Spacecraft_Component_Definition::Jump_Drive{20.f, 100.f, 1000., AU / 5, true};
	hull.engines = Spacecraft_Component_Definition::Engines{2., 0.1, 0.1};
	CHECK(builder->Build("traveler", {0, 0}));
	auto ship = builder->build_target.resolve();
	auto drive = ship->c_jump_drive_ptr;
	CHECK(drive->min_range == 1000. && drive->max_range == AU / 5);
	CHECK(drive->charge == 20.f && drive->charge_rate == 100.f && drive->intersystem);
	auto& orders = ship->c_spacecraft_ptr->Orders;
	orders.emplace_back(Order_Type::move, order_data::move{{100000, 0}});
	ship->c_spacecraft_ptr->Process_orders();
	CHECK(orders.front().Suborders.size() == 1);
	ship->c_spacecraft_ptr->Clear_Orders();

	Vector2d goal{AU * 0.55, 0};
	orders.emplace_back(Order_Type::move, order_data::move{goal});
	for (int i = 0; i < 30 && !orders.empty(); ++i)
	{
		ship->c_spacecraft_ptr->Process_orders();
		drive->Step();
		CHECK(orders.empty() || orders.front().Suborders.size() <= 1);
	}
	CHECK(orders.empty() && ship->c_drawable_ptr->sprite.getPosition() == goal);

	hull.jump_drive->max_range = hull.jump_drive->min_range;
	auto other = make_builder();
	size_t count = Entity::Colony.size();
	CHECK(!other->c_constructor_ptr->Build("traveler", {0, 0}));
	CHECK(Entity::Colony.size() == count);
}

Entity* make_traveler(Vector2d position)
{
	auto ship = make_ship(position);
	ship->c_dynamic_ptr = &*Dynamic::Colony.emplace(ship, Vector2d{0, 0}, 0.0);
	ship->c_engines_ptr = &*Engines::Colony.emplace(ship, 2., 0.1, 0.1);
	ship->c_jump_drive_ptr = &*Jump_Drive::Colony.emplace(ship, 100.f, 100.f, 1000., AU / 5, true);
	ship->c_drawable_ptr->active_sprite = Active_Sprite::Icon;
	return ship;
}

void travel_tick(Entity* ship)
{
	ship->c_dynamic_ptr->Step();
	ship->c_engines_ptr->Step();
	ship->c_spacecraft_ptr->Process_orders();
	ship->c_jump_drive_ptr->Step();
}

Entity* add_field(Vector2d position, double radius)
{
	auto field = make_body(position);
	field->c_jump_inhibition_field_ptr = &*Jump_Inhibition_Field::Colony.emplace(field, radius, true);
	return field;
}

void inhibited_approach()
{
	auto field = add_field({0, 0}, 5000.);
	CHECK(!jump_approach_point({5050, 0}, {0, 0}, {0, 0}, 5000.));
	CHECK(!jump_approach_point({-7000, 5100}, {7000, 5100}, {0, 0}, 5000.));
	for (double start : {5050., 6150.})
	{
		auto ship = make_traveler({start, 0});
		auto& orders = ship->c_spacecraft_ptr->Orders;
		orders.emplace_back(Order_Type::move, order_data::move{{0, 0}});
		for (int i = 0; i < 3; ++i) travel_tick(ship);
		auto leaf = orders.front().get_current_order();
		if (start == 5050.) CHECK(leaf->type == Order_Type::move_sublight);
		else CHECK(get<order_data::jump_intrasystem>(leaf->data).destination.x == 5100.);
		for (int i = 0; i < 3000 && !orders.empty(); ++i) travel_tick(ship);
		CHECK(orders.empty());
		CHECK(ship->c_drawable_ptr->sprite.getPosition().get_length() < 10.);
	}
	auto overlap = add_field({5100, 0}, 250.);
	auto ship = make_traveler({8000, 0});
	auto& orders = ship->c_spacecraft_ptr->Orders;
	orders.emplace_back(Order_Type::move, order_data::move{{0, 0}});
	for (int i = 0; i < 4500 && !orders.empty(); ++i) travel_tick(ship);
	CHECK(orders.empty());
	field->c_jump_inhibition_field_ptr->Destroy();
	overlap->c_jump_inhibition_field_ptr->Destroy();
}

void mobile_inhibitors()
{
	auto ship = make_traveler({30000, 0});
	ship->c_jump_inhibition_field_ptr = &*Jump_Inhibition_Field::Colony.emplace(ship, 1500., true);
	Vector2d goal{30000, 10000};
	auto& orders = ship->c_spacecraft_ptr->Orders;
	orders.emplace_back(Order_Type::move, order_data::move{goal});
	for (int i = 0; i < 10 && !orders.empty(); ++i) travel_tick(ship);
	CHECK(orders.empty());
	CHECK(ship->c_drawable_ptr->sprite.getPosition() == goal);

	auto other = make_traveler({30000, 10000});
	CHECK(inhibiting_field_at(*other, goal) == ship);
	ship->c_jump_inhibition_field_ptr->active = false;
	CHECK(!inhibiting_field_at(*other, goal));
	auto drive = other->c_jump_drive_ptr;
	drive->charge = 0;
	drive->charge_rate = 50;
	drive->destination = Vector2d{40000, 10000};
	drive->Step();
	CHECK(holds_alternative<Vector2d>(drive->destination));
	ship->c_jump_inhibition_field_ptr->active = true;
	drive->Step();
	CHECK(holds_alternative<std::nullptr_t>(drive->destination));
	CHECK(other->c_drawable_ptr->sprite.getPosition() == goal);
	ship->c_jump_inhibition_field_ptr->active = false;
	drive->destination = Vector2d{40000, 10000};
	drive->Step();
	CHECK(other->c_drawable_ptr->sprite.getPosition().x == 40000);
}

void movement_failures()
{
	auto ship = make_traveler({0, 0});
	auto& orders = ship->c_spacecraft_ptr->Orders;
	Vector2d valid{100, 0};
	Vector2d gap{2 * AU, 0};
	CHECK(issue_move(*ship, valid, false));
	CHECK(!issue_move(*ship, gap, false));
	CHECK(orders.size() == 1 && get<order_data::move>(orders.front().data).destination == valid);
	orders.emplace_front(Order_Type::move, order_data::move{gap});
	auto drive = ship->c_jump_drive_ptr;
	ship->c_jump_drive_ptr = nullptr;
	for (int i = 0; i < 150 && !orders.empty(); ++i)
	{
		ship->c_dynamic_ptr->Step();
		ship->c_engines_ptr->Step();
		ship->c_spacecraft_ptr->Process_orders();
	}
	CHECK(orders.empty() && has_arrived(*ship, valid));

	ship->c_jump_drive_ptr = drive;
	auto engines = ship->c_engines_ptr;
	ship->c_engines_ptr = nullptr;
	CHECK(!issue_move(*ship, {200, 0}, false));
	CHECK(issue_move(*ship, {5000, 0}, false));
	for (int i = 0; i < 8 && !orders.empty(); ++i)
	{
		ship->c_spacecraft_ptr->Process_orders();
		drive->Step();
	}
	CHECK(orders.empty() && ship->c_drawable_ptr->sprite.getPosition().x == 5000);
	ship->c_engines_ptr = engines;

	auto home = Systems.front();
	Vector2d remote{4 * AU, 0};
	auto system = make_body(remote);
	system->c_star_system_ptr = &*Star_System::Colony.emplace(system, AU);
	CHECK(find_route(home, home)->empty());
	CHECK(!find_route(home, system));
	CHECK(!issue_move(*ship, remote, false));
	auto node = make_body({5000, 0});
	auto exit = make_body(remote);
	node->c_collidable_ptr = &*Collidable::Colony.emplace(node, 25.0);
	node->c_jump_node_ptr = &*Jump_Node::Colony.emplace(node, 100.f);
	home->c_star_system_ptr->jump_node_entity_ptrs.push_back(node);
	CHECK(!find_route(home, system));
	node->c_jump_node_ptr->destination_node_ptr = exit;
	CHECK(find_route(home, system)->size() == 1);
	drive->intersystem = false;
	CHECK(!issue_move(*ship, remote, false));
	drive->destination = system;
	drive->Step();
	CHECK(ship->c_drawable_ptr->in_system_ptr == home);

	drive->intersystem = true;
	CHECK(issue_move(*ship, remote, false));
	CHECK(issue_move(*ship, {5100, 0}, true));
	travel_tick(ship);
	node->c_jump_node_ptr->destination_node_ptr = nullptr;
	for (int i = 0; i < 150 && !orders.empty(); ++i) travel_tick(ship);
	CHECK(orders.empty() && ship->c_drawable_ptr->sprite.getPosition().x > 5098);
	node->c_jump_node_ptr->destination_node_ptr = exit;
	CHECK(issue_move(*ship, remote, false));
	for (int i = 0; i < 150 && !orders.empty(); ++i) travel_tick(ship);
	CHECK(orders.empty() && ship->c_drawable_ptr->in_system_ptr == system);
}

template<typename Operation>
bool throws_runtime_error(Operation operation)
{
	try { operation(); }
	catch (const std::runtime_error&) { return true; }
	return false;
}

void configuration()
{
	Parse_data();
	CHECK(num_of_systems > 0 && !magnitudes.empty() && !constellations.empty());
	const string settings = R"({"screen_resolution.x":1280,"screen_resolution.y":720,"windowed":true,
		"camera_scrolling_speed":10,"camera_smoothing_factor":8,"fps_cap":0,"num_of_systems":10})";
	const string stars = R"({"magnitudes":["Alpha"],"constellations":["Ori"]})";
	parse_game_data(settings, stars);
	CHECK(frame_pacing.mode == Frame_Mode::Uncapped && frame_pacing.interval.count() == 0);
	CHECK(frame_pacing_for(-1).mode == Frame_Mode::VSync);
	auto limited = frame_pacing_for(60);
	CHECK(limited.mode == Frame_Mode::Limited && limited.interval.count() == 16666666);
	for (double cap : {1e-100, 1e10, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
		CHECK(throws_runtime_error([&] { frame_pacing_for(cap); }));

	auto reject = [&](string key, string replacement) {
		auto invalid = settings;
		invalid.replace(invalid.find(key), key.size(), replacement);
		CHECK(throws_runtime_error([&] { parse_game_data(invalid, stars); }));
	};
	reject("1280", "0");
	reject("720", "20000");
	reject("true", "1");
	reject(":8,", ":0.5,");
	reject(":10}", ":-1}");
	reject(":10}", ":0}");
	reject("fps_cap", "unrecognized");
	CHECK(throws_runtime_error([&] { parse_game_data("{", stars); }));
	CHECK(throws_runtime_error([&] { parse_game_data(settings, R"({"magnitudes":[],"constellations":["Ori"]})"); }));
	CHECK(throws_runtime_error([&] { parse_game_data(settings, R"({"magnitudes":["Beta"],"constellations":[1]})"); }));
	CHECK(magnitudes.size() == 1 && magnitudes.front() == "Alpha" && num_of_systems == 10);
}

HRESULT WINAPI fail_device_creation(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
	const D3D_FEATURE_LEVEL*, UINT, UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**,
	ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**)
{
	return E_FAIL;
}

void create_software_device()
{
	check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
		D3D11_SDK_VERSION, D3D11_Device.GetAddressOf(), nullptr, D3D11_Device_Context.GetAddressOf()),
		"Create test WARP device");
}

void startup_failures()
{
	try
	{
		Application_Lifetime app;
		InitializeDirect3d11App(fail_device_creation);
		CHECK(false);
	}
	catch (const std::runtime_error& error)
	{
		CHECK(string(error.what()).find("D3D11CreateDeviceAndSwapChain failed (HRESULT 0x80004005)") != string::npos);
	}
	CHECK(!SwapChain && !D3D11_Device && !D3D11_Device_Context);
	CHECK(throws_runtime_error([] { Load_Texture_Atlas("missing", L"missing.png", "missing.json"); }));

	// Retain one reference to verify that unwinding frees all device children and context bindings.
	ComPtr<ID3D11Device> observer;
	try
	{
		Application_Lifetime app;
		create_software_device();
		observer = D3D11_Device;
		D3D11_BUFFER_DESC desc{};
		desc.ByteWidth = 64;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		check_hresult(D3D11_Device->CreateBuffer(&desc, nullptr, VertexBuffer.GetAddressOf()), "Test vertex buffer");
		desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		check_hresult(D3D11_Device->CreateBuffer(&desc, nullptr, IndexBuffer.GetAddressOf()), "Test index buffer");
		D3D11_Device_Context->IASetIndexBuffer(IndexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
		CD3D11_DEPTH_STENCIL_DESC depth(D3D11_DEFAULT);
		check_hresult(D3D11_Device->CreateDepthStencilState(&depth, pDepthdisabledStencilState.GetAddressOf()), "Test depth state");
		ImGui::CreateContext();
		imgui_dx11_ready = ImGui_ImplDX11_Init(D3D11_Device.Get(), D3D11_Device_Context.Get());
		CHECK(imgui_dx11_ready);
		load_shader(L"missing.cso");
		CHECK(false);
	}
	catch (const std::runtime_error& error)
	{
		CHECK(string(error.what()).find("D3DReadFileToBlob missing.cso") != string::npos);
	}
	CHECK(!ImGui::GetCurrentContext() && !imgui_dx11_ready);
	CHECK(!VertexBuffer && !IndexBuffer && !pDepthdisabledStencilState);
	CHECK(!D3D11_Device_Context && !D3D11_Device);
	CHECK(observer.Reset() == 0);
	CleanUp();
}

void write_test_atlas()
{
	// A 33-pixel strip gives each region its own texel. Exercise the real WIC and JSON paths.
	BITMAPFILEHEADER header{};
	BITMAPINFOHEADER info{};
	info.biSize = sizeof(info);
	info.biWidth = 33;
	info.biHeight = 1;
	info.biPlanes = 1;
	info.biBitCount = 32;
	DWORD pixels[33]{};
	header.bfType = 0x4D42;
	header.bfOffBits = sizeof(header) + sizeof(info);
	header.bfSize = header.bfOffBits + sizeof(pixels);
	std::ofstream bmp("jnc-test-atlas.bmp", std::ios::binary);
	bmp.write(reinterpret_cast<const char*>(&header), sizeof(header));
	bmp.write(reinterpret_cast<const char*>(&info), sizeof(info));
	bmp.write(reinterpret_cast<const char*>(pixels), sizeof(pixels));
	CHECK(bmp.good());

	std::ofstream json("jnc-test-atlas.json");
	json << R"({"meta":{"size":{"w":33,"h":1}},"frames":[)";
	for (int i = 0; i < 33; ++i)
	{
		if (i) json << ',';
		json << R"({"filename":"region)" << i << R"(","frame":{"x":)" << i << R"(,"y":0,"w":1,"h":1}})";
	}
	json << "]}";
	CHECK(json.good());
}

void texture_storage()
{
	Application_Lifetime app;
	create_software_device();
	write_test_atlas();
	auto load_animation = [](string name) {
		Load_Texture_Animated(name, L"jnc-test-atlas.bmp", {33, 1}, 32, 1.f, {1, 1}, true);
	};
	CHECK(throws_runtime_error([] { Load_Texture_Animated("missing", L"missing.bmp", {1, 1}, 0, 1.f, {1, 1}, true); }));
	CHECK(next_texture_slot() == 0);
	load_animation("first");
	auto first = name_animation_map.at("first");
	Load_Texture_Atlas("atlas", L"jnc-test-atlas.bmp", "jnc-test-atlas.json");
	CHECK(Texture_Atlas_Subrects.size() == 33);
	for (int i = 0; i < 33; ++i)
	{
		auto region = name_texture_atlas_subrect_map.at("region" + to_string(i));
		CHECK(region == &Texture_Atlas_Subrects[i]);
		CHECK(region->texture_atlas == &Texture_Atlases.front());
		CHECK(region->topleft.x == float(i) / 33.f);
	}

	for (int i = 2; i < TEXTURE_SLOTS; ++i) load_animation("animation" + to_string(i));
	CHECK(&Animations.front() == first && first->texture_animated == &Animated_Textures.front());
	CHECK(throws_runtime_error([&] { load_animation("overflow"); }));
	CHECK(throws_runtime_error([] { Load_Texture_Atlas("overflow", L"jnc-test-atlas.bmp", "jnc-test-atlas.json"); }));
	CHECK(Texture_Atlases.size() + Animated_Textures.size() == TEXTURE_SLOTS);
	bind_textures();
	for (int i = 0; i < TEXTURE_SLOTS; ++i)
	{
		ComPtr<ID3D11ShaderResourceView> actual;
		D3D11_Device_Context->PSGetShaderResources(i, 1, actual.GetAddressOf());
		auto expected = i == 1 ? Texture_Atlases.front().resource_view.Get() :
			Animated_Textures[i == 0 ? 0 : i - 1].resource_view.Get();
		CHECK(actual && actual.Get() == expected);
	}
}

int main() try
{
	screen_resolution = {1280, 720};
	camera.position = {-4 * AU, -4 * AU};
	camera.refresh();
	debug = false;
	Animated_Textures.emplace_back(next_texture_slot(), "fixture", Vector2i{4, 1}, 3, 1.f, Vector2i{1, 1});
	Animations.emplace_back(&Animated_Textures.back(), true);
	name_animation_map["redbeamglow"] = name_animation_map["exp_1"] = &Animations.back();
	auto home = make_body({0, 0});
	home->c_star_system_ptr = &*Star_System::Colony.emplace(home, AU);

	beam_lifetime();
	idle_turret();
	lost_build_target();
	construction_sites();
	bounded_jump_plan();
	inhibited_approach();
	mobile_inhibitors();
	movement_failures();
	configuration();
	startup_failures();
	texture_storage();
	std::cout << "Regression tests passed\n";
}
catch (const std::exception& error)
{
	std::cerr << "Regression failed: " << error.what() << '\n';
	return EXIT_FAILURE;
}
