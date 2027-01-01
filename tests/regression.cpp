#include "../Functions.h"
#include "../Navigation.h"
#include "math/suite.h"

using namespace Component;

// Graphics stay off camera. These tests exercise the simulation without a D3D device.
Entity* make_body(Vector2d position)
{
	auto entity = &*Entity::Colony.emplace();
	Sprite sprite{Shader_Lighting_Mode::no_lighting, Colors::White, Draw_Layer::Spacecrafts,
				  static_cast<Texture_Atlas_Subrect*>(nullptr), Blend_Mode::Alpha, position, 0.0, {20, 20}};
	entity->c_drawable_ptr = &*Drawable::Colony.emplace(entity, sprite);
	entity->set_system(find_system_at(position));
	return entity;
}

Entity* make_ship(Vector2d position)
{
	auto ship = make_body(position);
	ship->c_spacecraft_ptr = &*Spacecraft::Colony.emplace(ship, 10);
	ship->c_collidable_ptr = &*Collidable::Colony.emplace(ship, 10.0);
	ship->set_system(find_system_at(position));
	return ship;
}

void beam_lifetime()
{
	auto& beams = Systems.front()->c_star_system_ptr->Beams;
	auto target = make_ship({200, 0});
	auto shooter = make_ship({0, 0});
	auto& weapons = *Weapons::Colony.emplace(shooter);
	shooter->c_weapons_ptr = &weapons;
	weapons.Turrets.emplace_back(WeaponId::Winter_King_Beam, shooter, Vector2d{0, 0}, nullptr, Vector2d{1, 1});
	auto ref = target->get_reference();
	weapons.Attack_Entity(ref);
	shooter->c_spacecraft_ptr->hull_points = 0;
	simulate_tick();
	CHECK(beams.empty());

	shooter = make_ship({0, 0});
	auto source = shooter->get_reference();
	beams.emplace_back(*shooter, Vector2d{0, 0}, *target, Vector2f{0, 0}, Vector2f{0, 0},
					   1.f, 300.f, Colors::Red, 1000.f, Colors::Red, Systems.front()->c_star_system_ptr);
	CHECK(!beams.front().Step());
	CHECK(target->c_spacecraft_ptr->hull_points == 999.f);
	auto orphan = beams.front();
	shooter->c_spacecraft_ptr->hull_points = 0;
	simulate_tick();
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
	auto& turret = weapons.Turrets.emplace_back(WeaponId::Winter_King_Beam, ship, Vector2d{0, 0}, nullptr, Vector2d{1, 1});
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
	simulate_tick();
	CHECK(turret.target_entity.id == 0);
	CHECK(!ref.is_valid());
}

Entity* make_builder()
{
	auto ship = make_ship({500, 0});
	ship->c_builder_ptr = &*ShipBuilder::Colony.emplace(ship);
	return ship;
}

void lost_build_target()
{
	auto builder = make_builder();
	auto hull = make_ship({600, 0});
	hull->c_spacecraft_ptr->under_construction = true;
	auto ref = hull->get_reference();
	builder->c_builder_ptr->build_target = ref;
	Context_Menu::open = true;
	Context_Menu::entity_clicked_on = ref;
	order_data::attack queued{ref};
	CHECK(queued.target_position().has_value());
	CHECK(resolve_menu_target() == hull);
	hull->c_spacecraft_ptr->hull_points = 0;
	simulate_tick();
	auto replacement = make_ship({600, 0});
	replacement->c_spacecraft_ptr->hull_points = 25.f;
	CHECK(!ref.resolve());
	CHECK(!queued.target_position().has_value());
	CHECK(!resolve_menu_target() && !Context_Menu::open && !Context_Menu::entity_clicked_on);
	builder->c_builder_ptr->Step();
	CHECK(!builder->c_builder_ptr->build_target.resolve());
	CHECK(replacement->c_spacecraft_ptr->hull_points == 25.f);
}

void construction_sites()
{
	auto ship = make_builder();
	auto builder = ship->c_builder_ptr;
	EntityTemplate hull{};
	hull.scaling = {20, 20};
	hull.ji_field = Spacecraft_Component_Definition::Jump_Inhibition_Field{1500};
	entityTemplateMap["fixture"] = hull;

	size_t count = Entity::Colony.size();
	Vector2d outside{meters_per_au + 1, 0};
	selection.select(ship);
	keyboard.Key_B.key_event = Key_Event::Pressed;
	mouse.world_position = outside;
	Process_Keyboard_Input();
	keyboard.Key_B.key_event = Key_Event::None;
	selection.clear();
	CHECK(ship->c_spacecraft_ptr->orders().empty());
	Order queued{order_data::construct{"fixture", outside}};
	queued.Execute(ship);
	queued.Check_if_finished(ship);
	CHECK(queued.state == Order_Status::Finished);
	CHECK(!builder->build_target.resolve());
	CHECK(Entity::Colony.size() == count);
	CHECK(builder->Build("fixture", {meters_per_au, 0}));
	CHECK(Entity::Colony.size() == count + 1);
	CHECK(builder->build_target.resolve()->c_drawable_ptr->in_system_ptr == Systems.front());
}

void bounded_jump_plan()
{
	auto builder = make_builder()->c_builder_ptr;
	auto& hull = entityTemplateMap["traveler"];
	hull.scaling = {20, 20};
	hull.jump_drive = Spacecraft_Component_Definition::Jump_Drive{20.f, 100.f, 1000., meters_per_au / 5, true};
	hull.engines = Spacecraft_Component_Definition::Engines{2., 0.1, 0.1};
	CHECK(builder->Build("traveler", {0, 0}));
	auto ship = builder->build_target.resolve();
	auto drive = ship->c_jump_drive_ptr;
	CHECK(drive->min_range == 1000. && drive->max_range == meters_per_au / 5);
	CHECK(drive->charge == 20.f && drive->charge_rate == 100.f && drive->intersystem);
	builder->construction_speed_multiplier = 1000.f;
	builder->Step();
	CHECK(ship->c_spacecraft_ptr->operational());
	auto& orders = ship->c_spacecraft_ptr->orders();
	ship->c_spacecraft_ptr->enqueue(order_data::move{{100000, 0}});
	ship->c_spacecraft_ptr->Process_orders();
	CHECK(orders.front().Suborders.size() == 1);
	ship->c_spacecraft_ptr->Clear_Orders();

	Vector2d goal{meters_per_au * 0.55, 0};
	ship->c_spacecraft_ptr->enqueue(order_data::move{goal});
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
	CHECK(!other->c_builder_ptr->Build("traveler", {0, 0}));
	CHECK(Entity::Colony.size() == count);
}

Entity* make_traveler(Vector2d position)
{
	auto ship = make_ship(position);
	ship->c_dynamic_ptr = &*Dynamic::Colony.emplace(ship, Vector2d{0, 0}, 0.0);
	ship->c_engines_ptr = &*Engines::Colony.emplace(ship, 2., 0.1, 0.1);
	ship->c_jump_drive_ptr = &*Jump_Drive::Colony.emplace(ship, 100.f, 100.f, 1000., meters_per_au / 5, true);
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
	field->set_system(find_system_at(position));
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
		auto& orders = ship->c_spacecraft_ptr->orders();
		ship->c_spacecraft_ptr->enqueue(order_data::move{{0, 0}});
		for (int i = 0; i < 3; ++i) travel_tick(ship);
		auto leaf = &orders.front().active_leaf();
		if (start == 5050.) CHECK(leaf->type() == Order_Type::move_sublight);
		else CHECK(get<order_data::jump_intrasystem>(leaf->data).destination.x == 5100.);
		for (int i = 0; i < 3000 && !orders.empty(); ++i) travel_tick(ship);
		CHECK(orders.empty());
		CHECK(ship->c_drawable_ptr->sprite.getPosition().get_length() < 10.);
	}
	auto overlap = add_field({5100, 0}, 250.);
	auto ship = make_traveler({8000, 0});
	auto& orders = ship->c_spacecraft_ptr->orders();
	ship->c_spacecraft_ptr->enqueue(order_data::move{{0, 0}});
	for (int i = 0; i < 4500 && !orders.empty(); ++i) travel_tick(ship);
	CHECK(orders.empty());
	field->c_jump_inhibition_field_ptr->Destroy();
	overlap->c_jump_inhibition_field_ptr->Destroy();
}

void mobile_inhibitors()
{
	auto ship = make_traveler({30000, 0});
	ship->c_jump_inhibition_field_ptr = &*Jump_Inhibition_Field::Colony.emplace(ship, 1500., true);
	ship->set_system(Systems.front());
	Vector2d goal{30000, 10000};
	auto& orders = ship->c_spacecraft_ptr->orders();
	ship->c_spacecraft_ptr->enqueue(order_data::move{goal});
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
	auto& orders = ship->c_spacecraft_ptr->orders();
	Vector2d valid{100, 0};
	Vector2d gap{2 * meters_per_au, 0};
	CHECK(issue_move(*ship, valid, false));
	CHECK(!issue_move(*ship, gap, false));
	CHECK(orders.size() == 1 && get<order_data::move>(orders.front().data).destination == valid);
	ship->c_spacecraft_ptr->Clear_Orders();
	ship->c_spacecraft_ptr->enqueue(order_data::move{gap});
	CHECK(issue_move(*ship, valid, true));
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
	Vector2d remote{4 * meters_per_au, 0};
	auto system = make_body(remote);
	system->c_star_system_ptr = &*Star_System::Colony.emplace(system, meters_per_au);
	CHECK(find_route(home, home)->empty());
	CHECK(!find_route(home, system));
	CHECK(!issue_move(*ship, remote, false));
	auto node = make_body({5000, 0});
	auto exit = make_body(remote);
	node->c_collidable_ptr = &*Collidable::Colony.emplace(node, 25.0);
	node->c_jump_node_ptr = &*Jump_Node::Colony.emplace(node, 100.f);
	node->set_system(home);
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
	auto parse_game_data = [](const string& settings, const string& stars) {
		std::ofstream("jnc-test-settings.json") << settings;
		std::ofstream("jnc-test-stars.json") << stars;
		Parse_data("jnc-test-settings.json", "jnc-test-stars.json");
	};
	Parse_data();
	CHECK(num_of_systems > 0 && !greek_letter_names.empty() && !constellations.empty());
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
	CHECK(greek_letter_names.size() == 1 && greek_letter_names.front() == "Alpha" && num_of_systems == 10);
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
		InitializeDirect3d11App(D3D_DRIVER_TYPE_HARDWARE, fail_device_creation);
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

void invalid_assets()
{
	Application_Lifetime app;
	create_software_device();
	write_test_atlas();
	const auto path = fs::current_path() / L"jnc-test-\u03b1.json";
	auto reject = [&](const string& json, const string& file, const string& reason) {
		std::ofstream(path, std::ios::binary) << json;
		constexpr const char* required[] = {"beam"};
		try
		{
			Load_Texture_Atlas("fixture", L"jnc-test-atlas.bmp", path, required);
			CHECK(false);
		}
		catch (const std::runtime_error& error)
		{
			CHECK(string(error.what()).find(file) != string::npos);
			CHECK(string(error.what()).find(reason) != string::npos);
		}
		CHECK(Texture_Atlases.empty() && Texture_Atlas_Subrects.empty() && name_texture_atlas_subrect_map.empty());
	};
	const string source = path_text(path);
	const string header = R"({"meta":{"size":{"w":33,"h":1}},"frames":[)";
	const string beam = R"({"filename":"beam","frame":{"x":0,"y":0,"w":1,"h":1}})";
	reject(R"({"meta":})", source, "byte 8");
	reject("{}", source, "missing atlas field meta");
	reject(header + R"({"filename":"beam","frame":{"x":0,"y":0,"w":1}}]})", source, "missing atlas field h");
	reject(header + R"({"filename":"beam","frame":{"x":33,"y":0,"w":1,"h":1}}]})", source, "outside atlas for beam");
	reject(header + beam + "," + beam + "]}", source, "duplicate atlas region beam");
	reject(header + R"({"filename":"other","frame":{"x":0,"y":0,"w":1,"h":1}}]})", source, "missing atlas region beam");
	reject(R"({"meta":{"size":{"w":34,"h":1}},"frames":[)" + beam + "]}", "jnc-test-atlas.bmp", "33x1, expected 34x1");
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

// Use real discard uploads and staging readback. Record draw calls without needing a window or shaders.
struct Batch_Context
{
	ComPtr<ID3D11Buffer> staging;
	ID3D11Buffer* bound = nullptr;
	UINT maps = 0, unmaps = 0;
	UINT fail_on_map = 0;
	vector<UINT> indexed_counts, line_counts;
	vector<int32_t> vertex_ids;

	void IASetVertexBuffers(UINT, UINT count, ID3D11Buffer** buffers, const UINT* stride, const UINT* offset)
	{
		CHECK(count == 1 && *stride == sizeof(Vertex) && *offset == 0);
		bound = *buffers;
		D3D11_BUFFER_DESC desc{};
		bound->GetDesc(&desc);
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		check_hresult(D3D11_Device->CreateBuffer(&desc, nullptr, staging.ReleaseAndGetAddressOf()), "Readback buffer");
	}

	void IASetIndexBuffer(ID3D11Buffer* buffer, DXGI_FORMAT format, UINT offset)
	{
		CHECK(buffer && format == DXGI_FORMAT_R32_UINT && !offset);
	}

	HRESULT Map(ID3D11Buffer* buffer, UINT subresource, D3D11_MAP mode, UINT flags, D3D11_MAPPED_SUBRESOURCE* data)
	{
		CHECK(bound == buffer && mode == D3D11_MAP_WRITE_DISCARD);
		if (++maps == fail_on_map) return E_FAIL;
		return D3D11_Device_Context->Map(buffer, subresource, mode, flags, data);
	}

	void Unmap(ID3D11Buffer* buffer, UINT subresource)
	{
		++unmaps;
		D3D11_Device_Context->Unmap(buffer, subresource);
	}

	void read_vertices(UINT count)
	{
		CHECK(maps == unmaps);
		D3D11_BUFFER_DESC desc{};
		staging->GetDesc(&desc);
		CHECK(count <= desc.ByteWidth / sizeof(Vertex));
		D3D11_Device_Context->CopyResource(staging.Get(), bound);
		D3D11_MAPPED_SUBRESOURCE data{};
		check_hresult(D3D11_Device_Context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &data), "Read back vertices");
		for (UINT i = 0; i < count; ++i)
		{
			int32_t id;
			std::memcpy(&id, static_cast<const char*>(data.pData) + sizeof(Vertex) * i, sizeof(id));
			vertex_ids.push_back(id);
		}
		D3D11_Device_Context->Unmap(staging.Get(), 0);
	}

	void DrawIndexed(UINT count, UINT start, INT base)
	{
		CHECK(count % 6 == 0 && !start && !base);
		indexed_counts.push_back(count);
		read_vertices(count / 6 * 4);
	}

	void Draw(UINT count, UINT start)
	{
		CHECK(count % 2 == 0 && !start);
		line_counts.push_back(count);
		read_vertices(count);
	}
};

void draw_batch_limits()
{
	Application_Lifetime app;
	create_software_device();
	auto buffer = [](UINT bytes, UINT binding) {
		D3D11_BUFFER_DESC desc{};
		desc.ByteWidth = bytes;
		desc.BindFlags = binding;
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		ComPtr<ID3D11Buffer> result;
		check_hresult(D3D11_Device->CreateBuffer(&desc, nullptr, result.GetAddressOf()), "Batch test buffer");
		return result;
	};
	auto vb = buffer(8 * sizeof(Vertex), D3D11_BIND_VERTEX_BUFFER);
	auto ib = buffer(12 * sizeof(DWORD), D3D11_BIND_INDEX_BUFFER);
	vector<Vertex> vertices;
	for (int i = 0; i < 12; ++i)
		vertices.emplace_back(i, 0, XMFLOAT2{}, Colors::White, XMFLOAT2{}, XMFLOAT2{});

	const auto quads = Topology_Type::Trianglelist;
	const auto lines = Topology_Type::Linelist;
	auto draw = [&](Batch_Context& context, Topology_Type topology, size_t count) {
		draw_vertex_batches(context, vb.Get(), topology == quads ? ib.Get() : nullptr,
			std::span<const Vertex>(vertices).first(count), topology);
	};
	for (auto topology : {quads, lines})
	{
		Batch_Context exact;
		draw(exact, topology, 0);
		CHECK(!exact.maps);
		draw(exact, topology, 8);
		CHECK(exact.maps == 1 && exact.unmaps == 1 && exact.vertex_ids.size() == 8);
		Batch_Context over;
		const size_t total = topology == quads ? 12 : 10;
		draw(over, topology, total);
		CHECK(over.maps == 2 && over.unmaps == 2 && over.vertex_ids.size() == total);
		for (size_t i = 0; i < total; ++i) CHECK(over.vertex_ids[i] == static_cast<int32_t>(i));
		if (topology == quads) CHECK((over.indexed_counts == vector<UINT>{12, 6}));
		else CHECK((over.line_counts == vector<UINT>{8, 2}));

		Batch_Context invalid;
		CHECK(throws_runtime_error([&] { draw(invalid, topology, 7); }));
		CHECK(!invalid.maps && !invalid.unmaps);
		Batch_Context failed;
		failed.fail_on_map = 2;
		CHECK(throws_runtime_error([&] { draw(failed, topology, total); }));
		CHECK(failed.maps == 2 && failed.unmaps == 1 && failed.vertex_ids.size() == 8);
	}
	ib = buffer(7 * sizeof(DWORD), D3D11_BIND_INDEX_BUFFER);
	Batch_Context index_limited;
	draw(index_limited, quads, 12);
	CHECK((index_limited.indexed_counts == vector<UINT>{6, 6, 6}));
	ib = buffer(5 * sizeof(DWORD), D3D11_BIND_INDEX_BUFFER);
	Batch_Context too_small;
	CHECK(throws_runtime_error([&] { draw(too_small, quads, 4); }));
	CHECK(!too_small.maps);

	vb = buffer(4 * max_quads_per_batch * sizeof(Vertex), D3D11_BIND_VERTEX_BUFFER);
	ib = buffer(6 * max_quads_per_batch * sizeof(DWORD), D3D11_BIND_INDEX_BUFFER);
	vertices.resize(4 * (max_quads_per_batch + 1), vertices.front());
	Batch_Context production;
	draw(production, quads, vertices.size());
	CHECK((production.indexed_counts == vector<UINT>{6 * max_quads_per_batch, 6}));

	Linelist odd(Colors::White, Draw_Layer::GUI_Lower, Blend_Mode::Opaque, {{0, 0}});
	CHECK(throws_runtime_error([&] { odd.Enqueue(); }));
	vector<Vector2d> empty;
	CHECK(linestrip_to_linelist(empty).empty());
	CHECK(linestrip_to_linelist(vector<Color>{Colors::White}).empty());
	CHECK(linestrip_to_linelist(vector<int>{1, 2, 3}) == vector<int>({1, 2, 2, 3}));
	odd.vertices.emplace_back(1, 0);
	odd.colors.clear();
	CHECK(throws_runtime_error([&] { odd.Enqueue(); }));
	odd.colors = {Colors::White};
	odd.blending_mode = Blend_Mode::Alpha;
	CHECK(throws_runtime_error([&] { odd.Enqueue(); }));
}

// Each gameplay scenario owns a fresh system. No device or window is needed for simulation.
void install_test_regions()
{
	// Simulation fixtures construct sprites without loading a real atlas.
	static Texture_Atlas_Subrect region{nullptr, {0, 0}, {1, 1}};
	for (const char* name : required_atlas_regions)
		name_texture_atlas_subrect_map.emplace(name, &region);
	entityTemplateMap["GTSC Faustus"] = make_faustus_template();
}

void reset_test_world()
{
	world_random.seed(1);
	combat_random.seed(2);
	cosmetic_random.seed(3);
	selection.clear();
	Context_Menu::open = false;
	Context_Menu::entity_clicked_on.reset();
	Systems.clear();
	Entity::live_entities_by_id.clear();
	Entity::Colony.clear();
	Star_System::Colony.clear();
	Drawable::Colony.clear();
	Collidable::Colony.clear();
	Dynamic::Colony.clear();
	Engines::Colony.clear();
	Weapons::Colony.clear();
	Selectable::Colony.clear();
	Jump_Node::Colony.clear();
	Star::Colony.clear();
	Planet::Colony.clear();
	Spacecraft::Colony.clear();
	Jump_Drive::Colony.clear();
	Jump_Inhibition_Field::Colony.clear();
	ShipBuilder::Colony.clear();
	CleanUp();
	debug = false;
	screen_resolution = {1280, 720};
	camera.position = camera.target_position = {-4 * meters_per_au, -4 * meters_per_au};
	camera.set_zoom(1.);
	camera.target_world_units_per_pixel = 1.;
	install_test_regions();
	Animated_Textures.emplace_back(next_texture_slot(), "fixture", Vector2i{4, 1}, 3, 1.f, Vector2i{1, 1});
	Animations.emplace_back(&Animated_Textures.back(), true);
	for (auto name : {"redbeamglow", "exp_1", "muzzle_flash", "missile_trail_1"})
		name_animation_map[name] = &Animations.back();
	auto home = make_body({0, 0});
	home->c_star_system_ptr = &*Star_System::Colony.emplace(home, meters_per_au);
}

void overlapping_inhibitors()
{
	for (bool reverse : {false, true})
	{
		reset_test_world();
		add_field({reverse ? 1000. : 0., 0}, 1500);
		add_field({reverse ? 0. : 1000., 0}, 1500);
		add_field({2500, 0}, 1500)->c_jump_inhibition_field_ptr->active = false;
		const Vector2d start{1e9, 0}, goal{500, 0};
		auto ship = make_traveler(start);
		CHECK(uninhibited_approach(*ship, start, goal) == Vector2d(2600, 0));
		for (auto destination : {goal, start})
		{
			CHECK(issue_move(*ship, destination, false));
			for (int i = 0; i < 1200 && !ship->c_spacecraft_ptr->orders().empty(); ++i)
				travel_tick(ship);
			CHECK(ship->c_spacecraft_ptr->orders().empty() && has_arrived(*ship, destination));
		}
	}
}

void swept_arrival()
{
	for (Vector2d start : {Vector2d{}, Vector2d{-542848496875.116211, 573075789527.732788}})
	{
		reset_test_world();
		Systems.front()->c_drawable_ptr->sprite.setPosition(start);
		auto ship = make_traveler(start);
		const auto goal = start + Vector2d{402, 1};
		CHECK(issue_move(*ship, goal, false));
		for (int i = 0; i < 230; ++i) travel_tick(ship);
		CHECK(ship->c_spacecraft_ptr->orders().empty() && has_arrived(*ship, goal));
		CHECK(!ship->c_engines_ptr->destination && ship->c_dynamic_ptr->velocity == Vector2d{});
		CHECK(ship->c_dynamic_ptr->angular_velocity == 0);

		// A parallel near miss must not stop or deflect a ship.
		ship->c_drawable_ptr->sprite.setPosition(start);
		ship->c_dynamic_ptr->velocity = {2, 0};
		ship->c_engines_ptr->destination = start + Vector2d{1, 1.25};
		ship->c_dynamic_ptr->Step();
		CHECK(ship->c_drawable_ptr->sprite.getPosition() == start + Vector2d(2, 0));
	}
}

void fixed_tick_timing()
{
	for (int fps : {30, 60, 144})
	{
		reset_test_world();
		auto ship = make_traveler({0, 0});
		ship->c_dynamic_ptr->velocity = {2, 0};
		ship->c_jump_drive_ptr->charge = 0;
		ship->c_jump_drive_ptr->charge_rate = 1;
		auto target = make_ship({500, 0});
		auto system = Systems.front()->c_star_system_ptr;
		system->Beams.emplace_back(*ship, Vector2d{0, 0}, *target, Vector2f{0, 0}, Vector2f{0, 0},
			1.f, 300.f, Colors::Red, 1000.f, Colors::Red, system);

		Simulation_Clock clock;
		int64_t previous = 0;
		for (int frame = 1; frame <= fps; ++frame)
		{
			const int64_t now = 1'000'000'000LL * frame / fps;
			const int due = clock.advance(nanoseconds{now - previous});
			for (int tick = 0; tick < due; ++tick) simulate_tick();
			previous = now;
		}
		CHECK(ship->c_drawable_ptr->sprite.getPosition().x == 120);
		CHECK(ship->c_jump_drive_ptr->charge == 60);
		CHECK(target->c_spacecraft_ptr->hull_points == 940);
		CHECK(number_of_active_lights == 0);
	}
	Simulation_Clock clock;
	CHECK(clock.advance(std::chrono::seconds{10}) == Simulation_Clock::max_catch_up);
	CHECK(clock.advance(nanoseconds{0}) == 0);
	CHECK(clock.advance(std::chrono::milliseconds{15}) == 0);
	clock.reset();
	CHECK(clock.advance(std::chrono::milliseconds{2}) == 0);
}

void zoom_independent_combat()
{
	struct Result { Vector2f start, end; float hp; size_t particles; };
	auto fire = [](double zoom) {
		reset_test_world();
		screen_resolution = {3540, 1860};
		camera.set_zoom(zoom);
		spawn_spacecraft_grid({0, 0}, 2);
		auto system = Systems.front()->c_star_system_ptr;
		auto shooter = system->spacecraft_entity_ptrs[0];
		auto target = system->spacecraft_entity_ptrs[1];
		combat_random.seed(1983275292);
		cosmetic_random.seed(1983275292);
		const auto world_state = world_random;
		shooter->c_drawable_ptr->update_visual_state();
		const auto cosmetics = cosmetic_random;
		shooter->c_engines_ptr->Step();
		CHECK(system->Particles.empty() && cosmetic_random == cosmetics);
		shooter->c_engines_ptr->destination = Vector2d{10000, 0};
		shooter->c_engines_ptr->Step();
		auto ref = target->get_reference();
		auto weapons = shooter->c_weapons_ptr;
		weapons->Attack_Entity(ref);
		weapons->Turrets.back().reload_timer = 0;
		weapons->Step();
		CHECK(system->Beams.size() == 1);
		auto& beam = system->Beams.front();
		for (int tick = 0; tick < 299; ++tick) CHECK(!beam.Step());
		CHECK(beam.Step());
		CHECK(world_random == world_state);
		return Result{beam.endpoint1_offset, beam.endpoint2_offset, target->c_spacecraft_ptr->hull_points, system->Particles.size()};
	};
	auto normal = fire(1.);
	auto icon = fire(10.);
	CHECK(normal.particles == 12 && icon.particles == 0);
	CHECK(normal.start == icon.start && normal.end == icon.end);
	CHECK(normal.hp < 1000 && normal.hp == icon.hp);
	std::cout << "Seeded beam damage at both zooms: " << 1000 - normal.hp << '\n';
}

void clear_scene_queues()
{
	for (auto& layer : Drawing_Layers) layer = Drawing_Layer{};
	number_of_active_lights = 0;
}

void sprite_culling(Texture_Atlas_Subrect* region)
{
	const auto layer = Draw_Layer::Effects_Higher;
	auto& vertices = Drawing_Layers[int(layer)].trianglelist_additive;
	camera.set_zoom(8.);
	Sprite beam{Shader_Lighting_Mode::no_lighting, Colors::Red, layer, region, Blend_Mode::Additive,
		camera.position, 0., {1000., 12. / 2.2}};
	for (double angle : {0., PI / 4, PI / 2})
	{
		beam.setRotation(angle);
		beam.Enqueue();
		CHECK(vertices.size() == 4);
		vertices.clear();
	}
	beam.setScaling({2, 2});
	beam.Enqueue();
	beam.setScaling({0, 1000});
	beam.Enqueue();
	beam.setScaling({1000, 5});
	beam.setPosition(camera.position + Vector2d{10000, 0});
	beam.Enqueue();
	CHECK(vertices.empty());
	camera.set_zoom(1.);
}

void circle_precision()
{
	reset_test_world();
	const auto center = camera.position;
	const double radius = system_radius / 5.;
	CHECK(visible_circle_vertices(center, radius).empty());
	camera.set_zoom(1e8);
	auto ring = visible_circle_vertices(center, radius);
	CHECK(ring.size() >= 24 && ring.size() % 2 == 0 && ring.front() == ring.back());
	for (size_t i = 0; i < ring.size(); i += 2)
	{
		const auto midpoint = (ring[i] + ring[i + 1]) / 2.;
		CHECK(std::abs(point_distance(center, midpoint) - radius) < .25 * camera.get_zoom());
	}
	// Halfway between old 256-gon vertices the old edge missed by over 2,000 km.
	camera.position = center + angle_rad_to_vector(PI / 256) * radius;
	for (double zoom : {1000., 1., Camera::minimum_zoom})
	{
		camera.set_zoom(zoom);
		const auto arc = visible_circle_vertices(center, radius);
		CHECK(!arc.empty() && arc.size() % 2 == 0 && arc.size() < 32);
		double closest = radius;
		for (size_t i = 0; i < arc.size(); i += 2)
			closest = min(closest, point_to_line_segment_distance(arc[i], arc[i + 1], camera.position));
		CHECK(closest < .5 * zoom);
	}
}

void rendering_geometry()
{
	reset_test_world();
	Application_Lifetime app;
	create_software_device();
	write_test_atlas();
	Load_Texture_Atlas("atlas", L"jnc-test-atlas.bmp", "jnc-test-atlas.json");
	name_texture_atlas_subrect_map["white"] = name_texture_atlas_subrect_map.at("region0");
	clear_scene_queues();
	sprite_culling(name_texture_atlas_subrect_map.at("region0"));
	const auto layer = Draw_Layer::GUI_Lower;
	const auto center = camera.position;
	Linelist{Colors::White, layer, Blend_Mode::Opaque,
		{center + Vector2d{-1e11, -7e10}, center + Vector2d{8.5e10, 5.95e10}}}.Enqueue();
	auto& vertices = Drawing_Layers[int(layer)].linelist_opaque;
	CHECK(vertices.size() == 2);
	auto a = vertices[0].position, b = vertices[1].position;
	CHECK(std::abs(a.y + 360) < .001 && std::abs(b.y - 360) < .001);
	CHECK(point_to_line_segment_distance(Vector2d{a.x, a.y}, Vector2d{b.x, b.y}, {}) < .001);
	vertices.clear();
	Linelist{layer, Blend_Mode::Opaque, {center - Vector2d{1280, 0}, center + Vector2d{1280, 0}},
		{Colors::Red, Colors::White}}.Enqueue();
	CHECK(vertices.size() == 2 && vertices[0].color.y == .25f && vertices[1].color.y == .75f);
	clear_scene_queues();
}

void scene_snapshot()
{
	auto trial = [](bool visible) {
		reset_test_world();
		Application_Lifetime app;
		create_software_device();
		write_test_atlas();
		Load_Texture_Atlas("atlas", L"jnc-test-atlas.bmp", "jnc-test-atlas.json");
		auto region = name_texture_atlas_subrect_map.at("region0");
		for (auto key : {"white", "beam", "particle"}) name_texture_atlas_subrect_map[key] = region;
		auto home = Systems.front();
		home->c_drawable_ptr->sprite.graphics = region;
		home->c_drawable_ptr->sprite.drawing_layer = Draw_Layer::Background_and_Universe;
		auto ship = make_ship({0, 0});
		ship->c_drawable_ptr->sprite.graphics = region;
		ship->c_dynamic_ptr = &*Dynamic::Colony.emplace(ship, Vector2d{10, 0}, 0.);
		ship->c_weapons_ptr = &*Weapons::Colony.emplace(ship);
		ship->c_weapons_ptr->Turrets.emplace_back(WeaponId::Winter_King_Beam, ship, Vector2d{0, 0}, region, Vector2d{2, 2});
		auto node = make_body({100, 0});
		node->c_jump_node_ptr = &*Jump_Node::Colony.emplace(node, 100.f);
		node->c_drawable_ptr->sprite.graphics = Animations.front();
		node->c_drawable_ptr->sprite.blending_mode = Blend_Mode::Additive;
		auto& animation = get<Animation>(node->c_drawable_ptr->sprite.graphics);
		if (visible) camera.position = {0, 0};
		camera.refresh();

		clear_scene_queues();
		enqueue_scene();
		CHECK(animation.current_frame == 0);
		auto& layer = Drawing_Layers[int(Draw_Layer::Spacecrafts)];
		if (visible)
		{
			CHECK(layer.trianglelist_additive.size() == 4);
			CHECK(layer.trianglelist_additive.front().uv_diffuse.x == 0.f);
		}
		auto target = make_ship({300, 0});
		target->c_drawable_ptr->sprite.graphics = region;
		target->c_drawable_ptr->sprite.drawing_layer = Draw_Layer::Background_and_Universe;
		auto system = home->c_star_system_ptr;
		system->Beams.emplace_back(*ship, Vector2d{0, 0}, *target, Vector2f{0, 0}, Vector2f{0, 0},
			1.f, 300.f, Colors::Red, 1000.f, Colors::Red, system);
		clear_scene_queues();
		simulate_tick();
		CHECK(layer.trianglelist_alpha.empty() && number_of_active_lights == 0);
		enqueue_scene();
		CHECK(animation.current_frame == 0);
		if (visible)
		{
			auto center = [](const vector<Vertex>& vertices) {
				CHECK(vertices.size() == 4);
				return (vertices[0].position.x + vertices[3].position.x) / 2;
			};
			CHECK(center(layer.trianglelist_alpha) == 10);
			CHECK(center(Drawing_Layers[int(Draw_Layer::Effects_Higher)].trianglelist_alpha) == 10);
			CHECK(ship->c_collidable_ptr->point_collides({10, 0}));
			CHECK(ship->c_collidable_ptr->point_collides({0, 0})); // exactly one radius behind
			CHECK(!ship->c_collidable_ptr->point_collides({-1, 0}));
			const auto& lights = pixel_shader_constants.Lights;
			CHECK(std::any_of(lights.begin(), lights.begin() + number_of_active_lights, [](const GpuLight& light) {
				return light.type == float(Light_Type::tube) && light.position1.x == 10 && light.position2.x == 290;
			}));
		}
		else CHECK(layer.trianglelist_alpha.empty() && number_of_active_lights == 0);
		clear_scene_queues();
		simulate_tick();
		CHECK(animation.current_frame == 1);
		CHECK(ship->c_drawable_ptr->sprite.getPosition().x == 20);
		return target->c_spacecraft_ptr->hull_points;
	};
	CHECK(trial(true) == 998);
	CHECK(trial(false) == 998);
}

void beam_surface_contact()
{
	reset_test_world();
	auto source = make_ship({-1000, 0});
	auto target = create_spacecraft(entityTemplateMap.at("GTSC Faustus"), {}, ShipStart::ReadyWithoutInhibitor);
	auto system = Systems.front()->c_star_system_ptr;
	const Vector2f aim{.44f, .24f};
	CHECK(!target->c_collidable_ptr->point_collides(SpriteToWorldCoords(aim, target->c_drawable_ptr->sprite)));
	Beam beam{*source, {}, *target, aim, aim, 1.f, 300.f, Colors::Red, 1000.f, Colors::Red, system};
	CHECK(std::abs(beam.light.position2.x + 277.) < 1e-10);
	CHECK(!beam.Step() && target->c_spacecraft_ptr->hull_points == 999);
	CHECK(std::abs(beam.light.position2.x + 277.) < 1e-10);
	CHECK(point_distance(SpriteToWorldCoords({.5, 0}, beam.sprite), beam.light.position2) < 1e-10);
	// Move the source high enough for the entire beam to miss.
	source->c_drawable_ptr->sprite.setPosition({-1000, 500});
	beam.endpoint1_offset = beam.endpoint2_offset = {.45f, .49f};
	CHECK(!beam.Step() && target->c_spacecraft_ptr->hull_points == 999);
	CHECK(beam.light.position2.x > 1000);
}

void moving_hull_impacts()
{
	reset_test_world();
	auto source = make_ship({-1000, -220});
	auto ship = create_spacecraft(entityTemplateMap.at("GTSC Faustus"), {}, ShipStart::ReadyWithoutInhibitor);
	auto system = Systems.front()->c_star_system_ptr;
	ship->c_dynamic_ptr->velocity = {0, 2};
	Vector2d velocity{8, 0};
	system->Projectiles.emplace_back(source->get_reference(), ship->get_reference(), 10.f, velocity, 20.f,
		Colors::White, nullptr, Blend_Mode::Alpha, Vector2d{-81, -220}, 0., Vector2d{50, 50}, Colors::White, 100.f, system);
	simulate_tick();
	CHECK(system->Projectiles.empty() && ship->c_spacecraft_ptr->hull_points == 990);
	CHECK(system->Effects.back().sprite.getPosition() == Vector2d(-79, -220));

	reset_test_world();
	source = make_ship({-100, 0});
	ship = make_traveler({});
	system = Systems.front()->c_star_system_ptr;
	ship->c_dynamic_ptr->velocity = {4, 0};
	system->Missiles.emplace_back(source->get_reference(), ship->get_reference(), 10.f, 8., .1, 1.f,
		Colors::White, nullptr, Blend_Mode::Alpha, Vector2d{-12, 0}, 0., Vector2d{1, 1}, Colors::White, 100.f, system);
	simulate_tick();
	CHECK(ship->c_spacecraft_ptr->hull_points == 990);
	CHECK(system->Effects.back().sprite.getPosition() == Vector2d(-8, 0));
	auto hull = ship->c_collidable_ptr;
	CHECK(!hull->first_hit_during_tick({11, 0}, {15, 0})); // parallel paths, always 11 m apart

	// A rotating thin hull covers the point only midway through the tick.
	hull->radius_or_polygon = collision_square;
	auto& sprite = ship->c_drawable_ptr->sprite;
	sprite.setScaling({20, 2});
	sprite.setRotation(-PI / 4);
	ship->c_dynamic_ptr->velocity = {};
	ship->c_dynamic_ptr->angular_velocity = PI / 2;
	CHECK(!hull->point_collides({12, 0}));
	simulate_tick();
	CHECK(!hull->point_collides({12, 0}));
	CHECK(hull->first_hit_during_tick({12, 0}, {12, 0}) == Vector2d(12, 0));

	ship->c_dynamic_ptr->velocity = {1, 0};
	ship->c_jump_drive_ptr->destination = Vector2d{3000, 0};
	simulate_tick();
	CHECK(sprite.getPosition() == Vector2d(3000, 0));
	CHECK(!hull->first_hit_during_tick({1500, 0}, {1501, 0}));
}

void collision_boundaries()
{
	reset_test_world();
	auto ship = make_ship({0, 0});
	auto hull = ship->c_collidable_ptr;
	auto check_contact = [&](Vector2d p) {
		CHECK(hull->point_collides(p));
		CHECK(hull->first_hit(p, p) == p);
		CHECK(hull->first_hit(p, p * 2.) == p);
		CHECK(hull->first_hit(p * 2., p) == p);
		CHECK(!hull->point_collides(p * 1.0001));
	};
	for (auto p : vector<Vector2d>{{10, 0}, {-10, 0}, {0, 10}, {0, -10}, {6, 8}})
		check_contact(p);
	hull->radius_or_polygon = collision_square;
	for (auto p : vector<Vector2d>{{10, 0}, {-10, 0}, {0, 10}, {0, -10},
		{10, 10}, {-10, 10}, {-10, -10}, {10, -10}})
		check_contact(p);
	CHECK(hull->first_hit({-20, -10}, {20, -10}) == Vector2d(-10, -10));
}

void local_combat()
{
	for (bool move_target : {true, false})
	{
		reset_test_world();
		spawn_spacecraft_grid({0, 0}, 2);
		auto system = Systems.front()->c_star_system_ptr;
		auto source = system->spacecraft_entity_ptrs[0];
		auto target = system->spacecraft_entity_ptrs[1];
		auto weapons = source->c_weapons_ptr;
		auto& orders = source->c_spacecraft_ptr->orders();
		CHECK(issue_attack(*source, *target, false));
		CHECK(!issue_attack(*source, *source, false) && orders.size() == 1);
		source->c_spacecraft_ptr->Process_orders();
		for (auto& mount : weapons->Turrets) mount.reload_timer = 0;
		weapons->Step();
		CHECK(system->Beams.size() == 1 && system->Missiles.size() == 1 && system->Projectiles.size() == 2);
		CHECK(system->Beams.front().damage == 1 && system->Missiles.front().damage == 10);
		CHECK(system->Projectiles.front().damage == 10);
		for (const auto& mount : weapons->Turrets)
			CHECK(mount.reload_timer == (mount.weapon_id == WeaponId::Winter_King_Beam ? 480 : 30));

		auto traveler = move_target ? target : source;
		auto remote = make_body({4 * meters_per_au, 0});
		remote->c_star_system_ptr = &*Star_System::Colony.emplace(remote, meters_per_au);
		auto entry = make_body(traveler->c_drawable_ptr->sprite.getPosition());
		entry->c_collidable_ptr = &*Collidable::Colony.emplace(entry, 50.0);
		entry->c_jump_node_ptr = &*Jump_Node::Colony.emplace(entry, 100.f);
		entry->c_jump_node_ptr->destination_node_ptr = make_body({4 * meters_per_au, 0});
		entry->set_system(Systems.front());
		traveler->c_jump_drive_ptr->charge = 100;
		traveler->c_jump_drive_ptr->destination = remote;
		traveler->c_jump_drive_ptr->Step();
		CHECK(traveler->c_drawable_ptr->in_system_ptr == remote);
		CHECK(!issue_attack(*source, *target, false) && orders.size() == 1);
		system->Step_Ordnance();
		CHECK(system->Beams.empty() && system->Missiles.empty() && system->Projectiles.empty());
		CHECK(target->c_spacecraft_ptr->hull_points == 1000);
		for (auto& mount : weapons->Turrets)
		{
			mount.target_entity = target->get_reference();
			mount.reload_timer = 0;
		}
		weapons->Step();
		for (auto& mount : weapons->Turrets) CHECK(!mount.target_entity.is_valid());
		for (auto& s : Star_System::Colony) CHECK(s.Beams.empty() && s.Missiles.empty() && s.Projectiles.empty());
		source->c_spacecraft_ptr->Process_orders();
		CHECK(orders.empty());
	}

	reset_test_world();
	auto system = Systems.front()->c_star_system_ptr;
	auto source = make_ship({-30, 0});
	auto target = make_ship({0, 0});
	auto hull = target->c_collidable_ptr;
	auto impact = hull->first_hit({-30, 0}, {30, 0});
	CHECK(impact && impact->x == -10);
	CHECK(hull->first_hit({-30, 10}, {30, 10}).has_value());
	CHECK(!hull->first_hit({-30, 11}, {30, 11}));
	CHECK(!hull->first_hit({-30, 0}, {-30, 0}));
	CHECK(hull->first_hit({0, 0}, {0, 0}).has_value());
	for (double extent : {1e9, -1e9})
	{
		const auto entry = hull->first_hit({-extent, 0}, {extent, 0});
		CHECK(entry && std::abs(entry->x + std::copysign(10., extent)) < 1e-6);
		CHECK(hull->first_hit({-extent, 10}, {extent, 10}) == Vector2d(0, 10));
		CHECK(!hull->first_hit({-extent, 11}, {extent, 11}));
		CHECK(!hull->first_hit({-extent, 12}, {extent, 12}));
	}
	Vector2d velocity{60, 0};
	Projectile shot{source->get_reference(), target->get_reference(), 10, velocity, 1, Colors::White, nullptr,
		Blend_Mode::Alpha, {-30, 0}, 0, {1, 1}, Colors::White, 100, system};
	CHECK(shot.Step() && target->c_spacecraft_ptr->hull_points == 990);
	CHECK(system->Effects.back().sprite.getPosition().x == -10);
	hull->radius_or_polygon = collision_square;
	target->c_drawable_ptr->sprite.setRotation(PI / 4);
	CHECK(hull->first_hit({-30, 0}, {30, 0}).has_value());
	CHECK(!hull->first_hit({-30, 20}, {30, 20}));
	Missile missile{source->get_reference(), target->get_reference(), 8, 60., 0.1, 1, Colors::White, nullptr,
		Blend_Mode::Alpha, {-30, 0}, 0, {1, 1}, Colors::White, 100, system};
	CHECK(missile.Step() && target->c_spacecraft_ptr->hull_points == 982);
	CHECK(missile.Step() && target->c_spacecraft_ptr->hull_points == 982);
}

void construction_lifecycle()
{
	EntityTemplate design{};
	design.scaling = {20, 20};
	design.max_hull_points = 5.f;
	design.engines = Spacecraft_Component_Definition::Engines{2., 0.1, 0.1};
	design.jump_drive = Spacecraft_Component_Definition::Jump_Drive{0.f, 1.f, 1000., meters_per_au / 5, true};
	design.ji_field = Spacecraft_Component_Definition::Jump_Inhibition_Field{1500.};
	design.builder = Spacecraft_Component_Definition::ShipBuilder{1.f};
	design.Turrets.push_back({"beam", WeaponId::Winter_King_Beam, {0, 0}});
	entityTemplateMap["fixture"] = design;
	auto start = [](Entity* builder) {
		builder->c_spacecraft_ptr->enqueue(order_data::construct{"fixture", {0, 0}});
		simulate_tick();
		auto hull = builder->c_builder_ptr->build_target.resolve();
		CHECK(hull && hull->c_weapons_ptr->Turrets.front().reload_timer == 480);
		CHECK(hull && hull->c_spacecraft_ptr->under_construction);
		CHECK(hull->c_spacecraft_ptr->construction_progress == 2);
		return hull;
	};
	auto system = Systems.front()->c_star_system_ptr;
	auto builder = make_builder();
	auto hull = start(builder);
	auto ref = hull->get_reference();
	selection.select(hull);
	CHECK(!issue_move(*hull, {200, 0}, false));
	CHECK(!issue_attack(*hull, *builder, false));
	CHECK(!hull->c_builder_ptr->Build("fixture", {100, 0}));
	CHECK(!hull->c_jump_inhibition_field_ptr->active && !inhibiting_field_at(*builder, {0, 0}));
	keyboard.Key_B.key_event = Key_Event::Pressed;
	mouse.world_position = {0, 0};
	Process_Keyboard_Input();
	keyboard.Key_B.key_event = Key_Event::None;
	CHECK(hull->c_spacecraft_ptr->orders().empty());
	hull->c_dynamic_ptr->velocity = {20, 0};
	auto& turret = hull->c_weapons_ptr->Turrets.front();
	turret.target_entity = builder->get_reference();
	turret.reload_timer = 0;
	simulate_tick();
	CHECK(hull->c_drawable_ptr->sprite.getPosition().x == 0 && hull->c_jump_drive_ptr->charge == 0);
	CHECK(system->Beams.empty() && system->Particles.empty());
	builder->c_spacecraft_ptr->Clear_Orders();
	CHECK(!ref.resolve() && !builder->c_builder_ptr->build_target.resolve());
	simulate_tick();
	CHECK(!Entity::live_entities_by_id.contains(ref.id) && selection.selected_entities_ptrs.empty());
	CHECK(system->spacecraft_entity_ptrs.size() == 1 && system->jump_inhibition_entity_ptrs.empty());

	hull = start(builder);
	ref = hull->get_reference();
	simulate_tick();
	simulate_tick();
	CHECK(hull->c_spacecraft_ptr->construction_progress == 4);
	// A lethal hit on the last construction tick must win over completion.
	auto attacker = make_ship({600, 0});
	system->Beams.emplace_back(*attacker, Vector2d{0, 0}, *builder, Vector2f{0, 0}, Vector2f{0, 0},
		1000.f, 2.f, Colors::Red, 1000.f, Colors::Red, system);
	simulate_tick();
	CHECK(!Entity::live_entities_by_id.contains(ref.id));
	CHECK(system->spacecraft_entity_ptrs.size() == 1 && system->spacecraft_entity_ptrs.front() == attacker);
	CHECK(system->jump_inhibition_entity_ptrs.empty());

	builder = make_builder();
	hull = start(builder);
	hull->c_spacecraft_ptr->hull_points -= 1;
	simulate_tick();
	simulate_tick();
	CHECK(hull->c_spacecraft_ptr->under_construction);
	simulate_tick();
	CHECK(hull->c_spacecraft_ptr->operational());
	CHECK(hull->c_spacecraft_ptr->construction_progress == 5 && hull->c_spacecraft_ptr->hull_points == 4);
	CHECK(inhibiting_field_at(*builder, {0, 0}) == hull);
	CHECK(issue_move(*hull, {200, 0}, false));
	CHECK(issue_attack(*hull, *builder, false));
	builder->c_spacecraft_ptr->Clear_Orders();
	CHECK(hull->get_reference().resolve() == hull);
}

void window_and_input()
{
	// A message-only window exercises the actual window procedure without displaying the game.
	WNDCLASS wc{};
	wc.lpfnWndProc = WndProc;
	wc.hInstance = GetModuleHandle(nullptr);
	wc.lpszClassName = L"JNC regression messages";
	check_win32(RegisterClass(&wc) != 0, "Test RegisterClass");
	auto window = CreateWindowEx(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
	check_win32(window != nullptr, "Test CreateWindowEx");

	running = window_focused = true;
	paused = clock_interrupted = false;
	CHECK(PostMessage(window, WM_KEYDOWN, 'P', 0));
	CHECK(PostMessage(window, WM_KEYDOWN, VK_SPACE, 0));
	CHECK(drain_window_messages() && !paused && clock_interrupted);
	SendMessage(window, WM_KEYDOWN, 'P', 0);
	CHECK(paused && running);
	SendMessage(window, WM_KEYDOWN, VK_SPACE, 1L << 30);
	CHECK(paused);
	SendMessage(window, WM_KEYDOWN, VK_SPACE, 0);
	CHECK(!paused);

	auto& button = mouse.Right_Button;
	button.sample(false, nanoseconds{});
	button.sample(true, nanoseconds{5});
	CHECK(button.pressed_down && button.key_event == Key_Event::Pressed);
	mouse.current_state.lX = 47;
	mouse.wheel_turns = 2;
	mouse.sample_valid = true;
	clock_interrupted = false;
	SendMessage(window, WM_KILLFOCUS, 0, 0);
	CHECK(!window_focused && clock_interrupted && !mouse.sample_valid);
	CHECK(!mouse.current_state.lX && !mouse.wheel_turns && !button.pressed_down);
	CHECK(button.key_event == Key_Event::None);
	SendMessage(window, WM_SETFOCUS, 0, 0);
	CHECK(window_focused);
	button.sample(true, nanoseconds{8});
	CHECK(!button.pressed_down && button.key_event == Key_Event::None);
	button.sample(false, nanoseconds{8});
	CHECK(button.key_event == Key_Event::None);
	button.sample(true, nanoseconds{4});
	button.sample(true, nanoseconds{5});
	CHECK(button.hold_time == nanoseconds{9});
	button.sample(false, nanoseconds{1});
	CHECK(button.key_event == Key_Event::Released);

	// Failed reads must not turn a held button into a release command.
	button.sample(true, nanoseconds{1});
	keyboard.Key_B.sample(false, nanoseconds{});
	keyboard.Key_B.sample(true, nanoseconds{1});
	Refresh_Input(nanoseconds{10});
	CHECK(button.key_event == Key_Event::None && !mouse.sample_valid);
	CHECK(keyboard.Key_B.key_event == Key_Event::None && !keyboard.Key_B.pressed_down);

	SendMessage(window, WM_KEYDOWN, 'P', 0);
	CHECK(PostMessage(window, WM_KEYDOWN, VK_ESCAPE, 0));
	CHECK(!drain_window_messages());
	running = true;
	CHECK(PostMessage(window, WM_SYSKEYDOWN, VK_F4, 1L << 29));
	CHECK(!drain_window_messages());
	running = true;
	CHECK(PostMessage(window, WM_CLOSE, 0, 0));
	CHECK(!drain_window_messages());
	running = true;
	CHECK(DestroyWindow(window) && !running);
	running = true;
	CHECK(!drain_window_messages()); // WM_QUIT posted by destruction
	CHECK(UnregisterClass(wc.lpszClassName, wc.hInstance));
	running = window_focused = true;
	paused = clock_interrupted = false;
}

void icon_picking()
{
	reset_test_world();
	ImGui::CreateContext();
	const auto& design = entityTemplateMap.at("GTSC Faustus");
	auto system = Systems.front();
	system->c_drawable_ptr->sprite.setScaling({2 * meters_per_au, 2 * meters_per_au});
	system->c_collidable_ptr = &*Collidable::Colony.emplace(system, collision_square);
	system->c_selectable_ptr = &*Selectable::Colony.emplace(system, "System");
	auto ship = create_spacecraft(design, {-10000, 0}, ShipStart::ReadyWithoutInhibitor);
	auto target = create_spacecraft(design, {}, ShipStart::ReadyWithoutInhibitor);
	auto other = create_spacecraft(design, {1600, 0}, ShipStart::ReadyWithoutInhibitor);
	camera.position = {};
	camera.set_zoom(100.);
	auto click = [](Key& button, float x) {
		mouse.world_position = ScreenPixelToWorld({x, 0});
		button.key_event = Key_Event::Pressed;
		Process_Mouse_Buttons();
		button.key_event = Key_Event::Released;
		Process_Mouse_Buttons();
		button.key_event = Key_Event::None;
	};
	click(mouse.Left_Button, 5);
	CHECK(selection.is_selected(target) && !target->c_collidable_ptr->point_collides(mouse.world_position));
	keyboard.Key_LSHIFT.pressed_down = true;
	click(mouse.Left_Button, 5);
	CHECK(selection.selected_entities_ptrs.empty());
	keyboard.Key_LSHIFT.pressed_down = false;
	selection.select(ship);
	click(mouse.Right_Button, 5);
	const auto& order = ship->c_spacecraft_ptr->orders().front();
	CHECK(get<order_data::attack>(order.data).target.resolve() == target);
	click(mouse.Wheel, 12);
	CHECK(resolve_menu_target() == other);
	camera.set_zoom(1.);
	click(mouse.Left_Button, 500);
	CHECK(selection.is_selected(system));
	camera.set_zoom(Camera::maximum_zoom);
	click(mouse.Wheel, 0);
	CHECK(!Context_Menu::entity_clicked_on);
	ImGui::DestroyContext();
}

void camera_picking()
{
	CHECK(!(game_window_style & (WS_THICKFRAME | WS_MAXIMIZEBOX)));
	ImGui::CreateContext();
	auto& io = ImGui::GetIO();
	camera_smoothing_factor = 8;
	camera_scrolling_speed = 10;
	camera.position = camera.target_position = {0, 0};
	camera.set_zoom(1.);
	camera.target_world_units_per_pixel = 2.;
	mouse.current_state = {};
	mouse.sample_valid = true;
	mouse.wheel_turns = 0;
	auto frame = [](Vector2f pixel, Key_Event left) {
		mouse.Left_Button.key_event = left;
		mouse.Left_Button.pressed_down = left == Key_Event::Pressed;
		mouse.screen_position_in_pixels = pixel;
		mouse.Refresh_Movement();
		update_camera_and_pointer();
		Process_Mouse_Buttons();
	};
	auto ship = make_traveler({562.5, 0});
	ship->c_selectable_ptr = &*Selectable::Colony.emplace(ship, "pick");
	frame({500, 0}, Key_Event::Pressed);
	CHECK(mouse.world_position.x == 562.5);
	CHECK(mouse.screen_position_for_imgui.x == 1140 && mouse.screen_position_for_imgui.y == 360);
	CHECK(WorldToScreenPixel(mouse.world_position).x == 500);
	camera.target_world_units_per_pixel = camera.get_zoom();
	frame({500, 0}, Key_Event::Released);
	CHECK(selection.is_selected(ship));

	// No held frame between press and release, and the drag runs towards negative X and Y.
	selection.clear();
	camera.set_zoom(1.);
	camera.target_world_units_per_pixel = 1.;
	frame({600, 40}, Key_Event::Pressed);
	frame({400, -40}, Key_Event::Released);
	CHECK(selection.is_selected(ship));
	selection.clear();
	io.WantCaptureMouse = true;
	frame({600, 40}, Key_Event::Pressed);
	io.WantCaptureMouse = false;
	frame({400, -40}, Key_Event::Released);
	CHECK(!selection.is_selected(ship));

	mouse.Wheel.key_event = Key_Event::Released;
	frame({200, 30}, Key_Event::None);
	CHECK(Context_Menu::open && !Context_Menu::entity_clicked_on);
	mouse.Wheel.key_event = Key_Event::None;
	camera.target_position = {400, 0};
	camera.target_world_units_per_pixel = 2.;
	frame({200, 30}, Key_Event::None);
	CHECK(mouse.world_position.x != 200);
	CHECK(issue_menu_move(*ship, false));
	const auto& move = get<order_data::move>(ship->c_spacecraft_ptr->orders().front().data);
	CHECK(move.destination == Vector2d(200, 30));

	auto anchor = mouse.world_position;
	mouse.wheel_turns = 1;
	frame({200, 30}, Key_Event::None);
	mouse.wheel_turns = 0;
	for (int i = 0; i < 10; ++i) frame({200, 30}, Key_Event::None);
	CHECK(point_distance(anchor, mouse.world_position) < 1e-8);
	CHECK(camera.world_rectangle.topleft == camera.relative_rectangle.topleft + camera.position);
	camera.set_zoom(0);
	CHECK(camera.get_zoom() > 0);
	camera.set_zoom(std::numeric_limits<double>::infinity());
	CHECK(std::isfinite(camera.get_zoom()));
	ImGui::DestroyContext();
}

void effect_lighting()
{
	reset_test_world();
	Light off{true, Colors::White, 1, 0, {0, 0}};
	Light invalid{false, Colors::White, 1, std::numeric_limits<float>::quiet_NaN(), {0, 0}};
	CHECK(off.disabled && off.culling_threshold_distance == 0 && invalid.disabled);
	Light tube{false, Colors::White, 1, 1, {0, 0}, {1, 1}};
	CHECK(tube.direction == 0 && tube.cone_exp == 0);
	Effect effect{{1, 2}, 0, {1, 1}, Colors::White, &Animations.front(), Blend_Mode::Additive,
		Draw_Layer::Effects_Higher, {3, 4}, false, 1, Colors::White, 10};
	CHECK(effect.light.position2 == Vector2d(0, 0) && effect.light.direction == 0 && effect.light.cone_exp == 0);
	effect.Step();
	CHECK(effect.light.position1 == Vector2d(4, 6) && effect.light.position1 == effect.sprite.getPosition());
}

void sprite_precision()
{
	Sprite hull{Shader_Lighting_Mode::no_lighting, Colors::White, Draw_Layer::Spacecrafts,
		nullptr, Blend_Mode::Alpha, {}, deg_to_rad(37.), {556, 442}};
	const Vector2d offset{12, -24};
	const auto local = WorldToSpriteCoords(offset, hull);
	for (Vector2d center : {Vector2d{5e11, 4e11}, Vector2d{1e16, -1e16}})
	{
		hull.setPosition(center);
		CHECK(WorldToSpriteCoords(center, hull) == Vector2d{});
		CHECK(point_distance(WorldToSpriteCoords(center + offset, hull), local) < 1e-14);
	}

	Matrix3x3d transform;
	transform.matrix[0] = {0, -3, 1e16};
	transform.matrix[1] = {5, 0, -1e16};
	const auto corners = sprite_corners(transform, {1e16, -1e16});
	CHECK(corners[0] == Vector2d(1.5, -2.5));
	CHECK(corners[1] == Vector2d(1.5, 2.5));
	CHECK(corners[2] == Vector2d(-1.5, -2.5));
	CHECK(corners[3] == Vector2d(-1.5, 2.5));
}

void system_membership()
{
	reset_test_world();
	auto home = Systems.front();
	auto ship = make_ship({0, 0});
	ship->c_jump_inhibition_field_ptr = &*Jump_Inhibition_Field::Colony.emplace(ship, 10., true);
	ship->set_system(home);
	auto& system = *home->c_star_system_ptr;
	system.spacecraft_entity_ptrs.clear();
	system.drawable_entity_ptrs.push_back(ship);
	ship->c_jump_inhibition_field_ptr->Destroy();
	ship->c_jump_inhibition_field_ptr->Destroy();
	ship->set_system(home);
	CHECK(std::count(system.drawable_entity_ptrs.begin(), system.drawable_entity_ptrs.end(), ship) == 1);
	CHECK(system.spacecraft_entity_ptrs == vector<Entity*>{ship});
	CHECK(system.jump_inhibition_entity_ptrs == vector<Entity*>{ship});
	ship->set_system(nullptr);
	ship->set_system(nullptr);
	CHECK(!ship->c_drawable_ptr->in_system_ptr && system.spacecraft_entity_ptrs.empty());
	CHECK(system.jump_inhibition_entity_ptrs.empty() && system.drawable_entity_ptrs.empty());
}

void order_kinds()
{
	static_assert(!std::is_constructible_v<Order, Order_Type, order_data::move>);
	Order order{order_data::move{{0, 0}}};
	CHECK(order.type() == Order_Type::move);
	order.data = order_data::move_sublight{{10, 0}};
	CHECK(order.type() == Order_Type::move_sublight);
	CHECK(get_order_state_string(static_cast<Order_Status>(99)) == "Unknown");
}

void cancel_active_leaf()
{
	reset_test_world();
	auto ship = make_traveler({0, 0});
	auto& craft = *ship->c_spacecraft_ptr;
	static_assert(std::is_const_v<std::remove_reference_t<decltype(craft.orders())>>);
	CHECK(issue_move(*ship, {20000, 0}, false));
	craft.Process_orders();
	craft.Process_orders();
	craft.Clear_Orders();
	craft.Clear_Orders();
	CHECK(craft.orders().empty());
	CHECK(holds_alternative<std::nullptr_t>(ship->c_jump_drive_ptr->destination));
	CHECK(issue_move(*ship, {50, 0}, true));
	for (int tick = 0; tick < 100 && !craft.orders().empty(); ++tick) travel_tick(ship);
	CHECK(craft.orders().empty() && has_arrived(*ship, {50, 0}));
}

void construction_template()
{
	reset_test_world();
	auto builder = make_builder()->c_builder_ptr;
	auto& design = entityTemplateMap["heavy"];
	design.scaling = {300, 200};
	design.crew = 80;
	design.max_hull_points = 2500.f;
	design.jump_drive = Spacecraft_Component_Definition::Jump_Drive{20.f, 1.f, 1000., 5000., true};
	Texture_Atlas_Subrect icon{nullptr, {0, 0}, {1, 1}};
	design.icon = &icon;
	design.set_collision_polygon({{0, 0}, {60, 0}, {30, 40}}, {60, 40});
	CHECK(builder->Build("heavy", {0, 0}));
	auto hull = builder->build_target.resolve();
	CHECK(hull->c_spacecraft_ptr->max_hull_points == 2500 && hull->c_spacecraft_ptr->crew == 80);
	CHECK(hull->c_jump_drive_ptr->charge == 20);
	CHECK(get<Texture_Atlas_Subrect*>(hull->c_drawable_ptr->icon->sprite.graphics) == &icon);
	CHECK(get<vector<Vector2d>>(hull->c_collidable_ptr->radius_or_polygon).back() == Vector2d(0, .5));
	entityTemplateMap.erase("heavy");
	reset_test_world();
}

void order_labels()
{
	reset_test_world();
	ImGui::CreateContext();
	auto& io = ImGui::GetIO();
	io.DisplaySize = {1280, 720};
	io.IniFilename = nullptr;
	CHECK(io.Fonts->Build());
	ImGui::NewFrame();
	auto system = Systems.front();
	system->c_selectable_ptr = &*Selectable::Colony.emplace(system, "Sector 100% %s");
	auto ship = make_ship({0, 0});
	ship->c_selectable_ptr = &*Selectable::Colony.emplace(ship, "%s 50%");
	ship->c_selectable_ptr->Draw_Sidebar_Info();
	Order first{order_data::move{{1, 1}}}, second{order_data::move{{1, 1}}};
	ImGui::Begin("Orders test");
	draw_order_treenode(first);
	auto id = ImGui::GetItemID();
	draw_order_treenode(second);
	CHECK(id != 0 && id != ImGui::GetItemID());
	ImGui::End();
	ImGui::EndFrame();
	first.state = Order_Status::In_Progress;
	ImGui::NewFrame();
	ImGui::Begin("Orders test");
	draw_order_treenode(first);
	CHECK(ImGui::GetItemID() == id);
	ImGui::End();
	ImGui::EndFrame();
	ImGui::DestroyContext();
}

void exhaust_budget()
{
	reset_test_world();
	spawn_spacecraft_grid({0, 0}, 10);
	auto& system = *Systems.front()->c_star_system_ptr;
	for (auto ship : system.spacecraft_entity_ptrs) ship->c_engines_ptr->Step();
	CHECK(system.Particles.empty());
	auto engine = system.spacecraft_entity_ptrs.front()->c_engines_ptr;
	engine->destination = Vector2d{50000, 0};
	for (int i = 0; i < 1100; ++i) engine->Step();
	CHECK(system.Particles.size() == 12000);
	for (int i = 0; i < 10; ++i) system.Step_Particles();
	CHECK(system.Particles.empty());
}

void fleet_command()
{
	reset_test_world();
	keyboard.Key_A.key_event = Key_Event::Pressed;
	Process_Keyboard_Input();
	auto first = make_ship({0, 0});
	first->c_weapons_ptr = &*Weapons::Colony.emplace(first);
	Process_Keyboard_Input();
	CHECK(first->c_spacecraft_ptr->orders().empty());
	auto second = make_ship({10, 0});
	Process_Keyboard_Input();
	const auto& orders = first->c_spacecraft_ptr->orders();
	CHECK(orders.size() == 1 && get<order_data::attack>(orders.front().data).target.resolve() == second);
	CHECK(second->c_spacecraft_ptr->orders().empty());
	first->set_system(nullptr);
	second->set_system(nullptr);
	Process_Keyboard_Input();
	CHECK(orders.size() == 1);
	keyboard.Key_A.key_event = Key_Event::None;
}

void ship_parity()
{
	reset_test_world();
	spawn_spacecraft_grid({0, 0}, 6);
	auto& ships = Systems.front()->c_star_system_ptr->spacecraft_entity_ptrs;
	auto grid = ships.front();
	CHECK(!grid->c_jump_inhibition_field_ptr && ships.back()->c_jump_inhibition_field_ptr->active);
	auto builder = grid->c_builder_ptr;
	CHECK(builder->Build("GTSC Faustus", {8000, 0}));
	auto hull = builder->build_target.resolve();
	CHECK(hull->c_jump_inhibition_field_ptr && !hull->c_jump_inhibition_field_ptr->active);
	builder->construction_speed_multiplier = 1000;
	builder->Step();
	CHECK(hull->c_jump_inhibition_field_ptr->active && hull->c_spacecraft_ptr->operational());
	CHECK(hull->c_spacecraft_ptr->hull_points == grid->c_spacecraft_ptr->hull_points);
	CHECK(hull->c_jump_drive_ptr->max_range == grid->c_jump_drive_ptr->max_range);
	CHECK(hull->c_weapons_ptr->Turrets.size() == grid->c_weapons_ptr->Turrets.size());
	const auto& outline = get<vector<Vector2d>>(grid->c_collidable_ptr->radius_or_polygon);
	CHECK(outline == get<vector<Vector2d>>(hull->c_collidable_ptr->radius_or_polygon));
	auto edges = std::minmax_element(outline.begin(), outline.end(), [](auto a, auto b) { return a.y < b.y; });
	CHECK(edges.first->y == -0.5 && edges.second->y > 0.49);
}

void system_generation()
{
	reset_test_world();
	auto home = Systems.front();
	home->c_selectable_ptr = &*Selectable::Colony.emplace(home, "Alpha Ori");
	greek_letter_names = {"Alpha"};
	constellations = {"Ori"};
	CHECK(name_system(false) == "Alpha Ori");
	CHECK(throws_runtime_error([] { name_system(true); }));

	home->c_drawable_ptr->sprite.setPosition({-1.26 * meters_per_au, -1.26 * meters_per_au});
	auto add = [](double x, double y) {
		auto system = make_body({x * meters_per_au, y * meters_per_au});
		system->c_star_system_ptr = &*Star_System::Colony.emplace(system, meters_per_au);
		return system;
	};
	auto east = add(1.26, -1.26);
	auto north = add(-1.26, 1.26);
	add(1.26, 1.26);
	galaxy_size = {10.06 * meters_per_au, 10.06 * meters_per_au};
	auto placement = place_system();
	CHECK(galaxy_size.x > 10.06 * meters_per_au && placement.nearest == east);
	CHECK(placement.nearest_squared >= min_system_spacing * min_system_spacing);
	CHECK(placement.nearest_squared <= max_lane_length * max_lane_length);
	name_animation_map["warpmap"] = &Animations.front();
	create_jump_lane(home, east);
	create_jump_lane(east, north);
	auto path = find_route(home, north);
	CHECK(path && *path == vector<Entity*>({east, north}));
	create_jump_lane(home, north);
	CHECK(find_route(home, north)->size() == 1);
	jump_node_lines.vertices.clear();
}

void debug_shortcuts()
{
	reset_test_world();
	CHECK(!show_demo_window);
	keyboard.Key_F1.key_event = keyboard.Key_E.key_event = Key_Event::Pressed;
	Process_Keyboard_Input();
	CHECK(show_demo_window);
	keyboard.Key_E.key_event = Key_Event::None;
	keyboard.Key_R.key_event = Key_Event::Pressed;
	Process_Keyboard_Input();
	CHECK(!show_demo_window);
	keyboard.Key_F1.key_event = keyboard.Key_R.key_event = Key_Event::None;
	auto& effects = Systems.front()->c_star_system_ptr->Effects;
	CHECK(effects.size() == 2);
	CHECK(get<Animation>(effects.front().sprite.graphics).looping);
	CHECK(!get<Animation>(effects.back().sprite.graphics).looping);
}

void unsupported_order()
{
	reset_test_world();
	auto ship = make_traveler({0, 0});
	ship->c_spacecraft_ptr->enqueue(order_data::colonize{});
	CHECK(issue_move(*ship, {10, 0}, true));
	ship->c_spacecraft_ptr->Process_orders();
	const auto& orders = ship->c_spacecraft_ptr->orders();
	CHECK(orders.size() == 1 && orders.front().type() == Order_Type::move);
	auto target = make_ship({200, 0});
	order_data::attack attack{target->get_reference()};
	const auto label = attack.get_string();
	target->c_spacecraft_ptr->hull_points = 0;
	simulate_tick();
	CHECK(!attack.target.resolve() && attack.get_string() == label);
}

void shader_layout()
{
	auto blob = load_shader(runtime_root() / "Shaders" / "PixelShader.cso");
	ComPtr<ID3D11ShaderReflection> reflection;
	check_hresult(D3DReflect(blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(reflection.GetAddressOf())),
		"Reflect pixel shader");
	auto buffer = reflection->GetConstantBufferByName("PS_constant_buffer");
	D3D11_SHADER_BUFFER_DESC desc{};
	CHECK(SUCCEEDED(buffer->GetDesc(&desc)) && desc.Size == sizeof(PS_Constant_Buffer));
	D3D11_SHADER_VARIABLE_DESC count{};
	CHECK(SUCCEEDED(buffer->GetVariableByName("number_of_active_lights")->GetDesc(&count)));
	CHECK(count.StartOffset == offsetof(PS_Constant_Buffer, number_of_active_lights));
}

void pixel_lighting()
{
	// Exercise the compiled game shaders on a floating-point target, without a swap chain.
	Application_Lifetime app;
	create_software_device();
	screen_resolution = {1, 1};
	auto device = D3D11_Device.Get();
	auto context = D3D11_Device_Context.Get();
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = desc.Height = 64;
	desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
	desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	desc.BindFlags = D3D11_BIND_RENDER_TARGET;
	ComPtr<ID3D11Texture2D> target, texture, readback;
	CHECK(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &target)));
	CHECK(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &BackBuffer_RTV)));
	initialize_render_pipeline();
	array<XMFLOAT4, 64 * 64> white;
	white.fill({1, 1, 1, 1});
	D3D11_SUBRESOURCE_DATA data{white.data(), 64 * sizeof(XMFLOAT4), 0};
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	CHECK(SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture)));
	ComPtr<ID3D11ShaderResourceView> view;
	CHECK(SUCCEEDED(device->CreateShaderResourceView(texture.Get(), nullptr, &view)));
	context->PSSetShaderResources(0, 1, view.GetAddressOf());
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	CHECK(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &readback)));

	const auto identity = DirectX::XMMatrixIdentity();
	context->UpdateSubresource(D3D11_VS_Constant_Buffer.Get(), 0, nullptr, &identity, 0, 0);
	context->VSSetConstantBuffers(0, 1, D3D11_VS_Constant_Buffer.GetAddressOf());
	context->PSSetConstantBuffers(0, 1, D3D11_PS_Constant_Buffer.GetAddressOf());
	PS_Constant_Buffer constants{};
	constants.number_of_active_lights.x = 1;
	auto& light = constants.Lights.front();
	light.color = {1, 0, .5f};
	light.falloff_exp = 2.f;
	light.cone_exp = 1.5f;
	auto render_pixel = [&](int slot) {
		context->UpdateSubresource(D3D11_PS_Constant_Buffer.Get(), 0, nullptr, &constants, 0, 0);
		Drawing_Layer layer;
		for (float y : {1.f, -1.f})
			for (float x : {-1.f, 1.f})
				layer.trianglelist_opaque.emplace_back(slot, 0, XMFLOAT2{x, y}, Colors::White,
					XMFLOAT2{.5f, .5f}, XMFLOAT2{-1, -1});
		layer.Draw();
		context->CopyResource(readback.Get(), target.Get());
		D3D11_MAPPED_SUBRESOURCE mapped{};
		CHECK(SUCCEEDED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
		auto pixel = *static_cast<XMFLOAT4*>(mapped.pData);
		context->Unmap(readback.Get(), 0);
		return pixel;
	};

	for (auto type : {Light_Type::point, Light_Type::tube, Light_Type::spotlight})
	{
		light.type = float(type);
		auto pixel = render_pixel(0);
		CHECK(pixel.x == 1 && pixel.y == 0 && pixel.z == .5f && pixel.w == 1);
	}
	light.position1 = {2, 0};
	CHECK(render_pixel(0).x == 0);
	light.position1 = {-2, 0};
	CHECK(std::abs(render_pixel(0).x - .25f) < 1e-5f);

	context->PSSetShaderResources(TEXTURE_SLOTS - 1, 1, view.GetAddressOf());
	CHECK(std::abs(render_pixel(TEXTURE_SLOTS - 1).x - .25f) < 1e-5f);
	for (int invalid : {-1, TEXTURE_SLOTS})
	{
		auto pixel = render_pixel(invalid);
		CHECK(pixel.x == 1 && pixel.y == 0 && pixel.z == 1 && pixel.w == 1);
	}

	// Measure complete WARP draws including upload and synchronous readback, without a timing threshold.
	const D3D11_VIEWPORT viewport{0, 0, 64, 64, 0, 1};
	context->RSSetViewports(1, &viewport);
	light.type = float(Light_Type::point);
	light.position1 = {0, 0};
	constants.Lights.fill(light);
	for (int count : {1, MAX_LIGHTS})
	{
		constants.number_of_active_lights.x = count;
		render_pixel(0);
		const auto start = std::chrono::steady_clock::now();
		for (int draw = 0; draw < 3; ++draw)
		{
			const auto pixel = render_pixel(0);
			CHECK(std::isfinite(pixel.x) && pixel.x > 0 && pixel.y == 0);
		}
		auto elapsed = duration_cast<microseconds>(std::chrono::steady_clock::now() - start);
		std::cout << "WARP 64x64 with " << count << " lights: " << elapsed.count() / 3 << " us/draw\n";
	}
}

void light_budget()
{
	number_of_active_lights = dropped_lights = 0;
	camera.set_zoom(1.);
	Light source{false, Colors::White, 1, 1, camera.position};
	for (int i = 0; i < MAX_LIGHTS + 2; ++i) source.Enqueue();
	CHECK(number_of_active_lights == MAX_LIGHTS && dropped_lights == 2);
	number_of_active_lights = dropped_lights = 0;
}

void desktop_bounds()
{
	Vector2i requested{3540, 1860};
	const RECT work{30, 20, 1396, 748}, frame{-8, -31, 8, 8};
	auto bounds = fit_window(requested, work, frame);
	CHECK(requested == Vector2i(1350, 689));
	CHECK(bounds.left == work.left && bounds.right == work.right && bounds.bottom == work.bottom);
	requested = {800, 600};
	bounds = fit_window(requested, work, frame);
	CHECK(requested == Vector2i(800, 600) && bounds.top > work.top && bounds.left > work.left);
	Parse_data();
	CHECK(std::find(constellations.begin(), constellations.end(), "Boötis") != constellations.end());
}

void ui_font_fallback()
{
	ImFontAtlas atlas;
	auto* font = load_ui_font(atlas, "missing-directory/optional.ttf", 18.f);
	CHECK(font && atlas.Build());
	CHECK(font->FontSize == 18.f);
	CHECK(font->FindGlyphNoFallback(0x00f6)); // Boötis
}

void selection_batches()
{
	reset_test_world();
	auto* first = make_ship({0, 0});
	auto* second = make_ship({1, 0});
	const vector<Entity*> batch{first, second, first};
	selection.select(batch);
	CHECK(selection.selected_entities_ptrs.size() == 2);
	selection.deselect(first);
	CHECK(!selection.is_selected(first) && selection.is_selected(second));
	selection.deselect(batch);
	CHECK(selection.selected_entities_ptrs.empty());
}

void generated_membership()
{
	reset_test_world();
	name_animation_map["warpmap"] = &Animations.front();
	auto* home = Systems.front();
	auto* remote = make_body({4 * meters_per_au, 0});
	remote->c_star_system_ptr = &*Star_System::Colony.emplace(remote, meters_per_au);
	jump_node_lines.vertices.clear();
	create_jump_lane(home, home);
	create_jump_lane(home, remote);
	create_jump_lane(remote, home);
	CHECK(jump_node_lines.vertices.size() == 2);
	spawn_celestial_bodies();
	for (auto* system : Systems)
	{
		auto& index = *system->c_star_system_ptr;
		CHECK(index.jump_node_entity_ptrs.size() == 1);
		CHECK(index.jump_inhibition_entity_ptrs == index.jump_node_entity_ptrs);
		CHECK(index.star_entity_ptrs.size() == 1);
		CHECK(index.drawable_entity_ptrs.size() == 2 + index.planet_entity_ptrs.size());
		for (auto* member : index.drawable_entity_ptrs)
			CHECK(member->c_drawable_ptr->in_system_ptr == system);
	}
	jump_node_lines.vertices.clear();
}

void system_search()
{
	reset_test_world();
	auto* home = Systems.front();
	home->c_star_system_ptr->radius = 10;
	auto* large = make_body({50, 0});
	large->c_star_system_ptr = &*Star_System::Colony.emplace(large, 45);
	const auto nearest = nearest_systems({12, 0});
	CHECK(nearest.nearest == home && nearest.second == large);
	CHECK(find_system_at({12, 0}) == large);
	CHECK(find_system_at({10, 0}) == home);
	CHECK(!find_system_at({96, 0}));
	const auto count = Entity::Colony.size();
	CHECK(!create_spacecraft(entityTemplateMap.at("GTSC Faustus"), {96, 0}, ShipStart::Ready));
	CHECK(Entity::Colony.size() == count);
}

void verify_shared_state(const Camera& view, const Selection& expected, Entity* ship);

void shared_headers()
{
	reset_test_world();
	auto* ship = make_ship({0, 0});
	selection.select(ship);
	verify_shared_state(camera, selection, ship);
}

void destruction_phase()
{
	reset_test_world();
	spawn_spacecraft_grid({0, 0}, 2);
	auto& system = *Systems.front()->c_star_system_ptr;
	const auto ships = system.spacecraft_entity_ptrs;
	selection.select(ships);
	vector<EntityHandle> lost;
	for (size_t i : {0, 1, 3})
	{
		lost.push_back(ships[i]->get_reference());
		ships[i]->c_spacecraft_ptr->hull_points = 0;
	}
	simulate_tick();
	for (auto handle : lost) CHECK(!handle.resolve() && !Entity::live_entities_by_id.contains(handle.id));
	CHECK(system.spacecraft_entity_ptrs == vector<Entity*>{ships[2]});
	CHECK(system.drawable_entity_ptrs == system.spacecraft_entity_ptrs);
	CHECK(ShipBuilder::Colony.size() == 1 && Weapons::Colony.size() == 1);
	CHECK(selection.selected_entities_ptrs.size() == 1 && selection.is_selected(ships[2]));
	CHECK(system.Effects.size() == 3);
	simulate_tick();
	CHECK(system.spacecraft_entity_ptrs.size() == 1);
}

void seeded_fleet_combat()
{
	struct Snapshot
	{
		vector<Vector2d> positions;
		vector<float> hull;
		vector<Vector2f> beam_aim;
		bool operator==(const Snapshot&) const = default;
	};

	auto fight = [](double zoom, int fps) {
		reset_test_world();
		screen_resolution = {3540, 1860};
		camera.position = {4500, 4500};
		camera.set_zoom(zoom);
		spawn_spacecraft_grid({0, 0}, 10);
		auto& system = *Systems.front()->c_star_system_ptr;
		const auto& ships = system.spacecraft_entity_ptrs;
		CHECK(ships.size() == 100);
		combat_random.seed(1983275292);
		const auto generation = world_random;
		vector<EntityHandle> fleet;
		for (size_t i = 0; i < ships.size(); ++i)
		{
			auto& ship = *ships[i];
			fleet.push_back(ship.get_reference());
			ship.c_drawable_ptr->update_visual_state();
			CHECK(issue_attack(ship, *ships[i ^ 1], false));
			ship.c_weapons_ptr->Turrets.back().reload_timer = 1;
			ship.c_dynamic_ptr->velocity = {0.25, 0};
		}
		// One moving pair produces a different amount of exhaust in each view.
		ships[0]->c_engines_ptr->destination = Vector2d{5000, 0};
		ships[1]->c_engines_ptr->destination = Vector2d{5000, 1000};

		vector<Snapshot> history;
		Simulation_Clock clock;
		int ticks = 0;
		int64_t previous = 0;
		for (int frame = 1; frame <= 10 * fps; ++frame)
		{
			const int64_t now = 1'000'000'000LL * frame / fps;
			const int due = clock.advance(nanoseconds{now - previous});
			previous = now;
			for (int n = 0; n < due; ++n)
			{
				simulate_tick();
				if (++ticks % 60) continue;
				auto& snapshot = history.emplace_back();
				for (auto handle : fleet)
				{
					auto* ship = handle.resolve();
					snapshot.positions.push_back(ship ? ship->c_drawable_ptr->sprite.getPosition() : Vector2d{});
					snapshot.hull.push_back(ship ? ship->c_spacecraft_ptr->hull_points : 0.f);
				}
				for (const auto& beam : system.Beams)
					snapshot.beam_aim.push_back(beam.current_endpoint_offset);
				if (ticks == 60) CHECK(system.Particles.empty() == (zoom == 10.));
			}
			for (auto* ship : ships) ship->c_drawable_ptr->update_visual_state();
		}
		CHECK(ticks == 600 && world_random == generation);
		CHECK(history.front().beam_aim.size() == 100 && !history.back().beam_aim.empty());
		CHECK(history.front().positions != history.back().positions);
		CHECK(history.back().hull != history.front().hull);
		return history;
	};

	const auto baseline = fight(1., 30);
	CHECK(fight(10., 30) == baseline);
	CHECK(fight(1., 144) == baseline);
	CHECK(fight(10., 144) == baseline);
	std::cout << "Seeded fleet matched at 10 checkpoints over 600 ticks\n";
}

int main() try
{
	// DirectXTK caches its WIC factory across fixtures. Keep COM alive until the last device is released.
	Application_Lifetime suite;
	screen_resolution = {1280, 720};
	camera.position = {-4 * meters_per_au, -4 * meters_per_au};
	camera.refresh();
	debug = false;
	install_test_regions();
	Animated_Textures.emplace_back(next_texture_slot(), "fixture", Vector2i{4, 1}, 3, 1.f, Vector2i{1, 1});
	Animations.emplace_back(&Animated_Textures.back(), true);
	name_animation_map["redbeamglow"] = name_animation_map["exp_1"] = &Animations.back();
	auto home = make_body({0, 0});
	home->c_star_system_ptr = &*Star_System::Colony.emplace(home, meters_per_au);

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
	invalid_assets();
	texture_storage();
	draw_batch_limits();
	reset_test_world();
	overlapping_inhibitors();
	swept_arrival();
	fixed_tick_timing();
	reset_test_world();
	zoom_independent_combat();
	reset_test_world();
	circle_precision();
	rendering_geometry();
	scene_snapshot();
	reset_test_world();
	beam_surface_contact();
	moving_hull_impacts();
	collision_boundaries();
	local_combat();
	reset_test_world();
	construction_lifecycle();
	reset_test_world();
	window_and_input();
	reset_test_world();
	icon_picking();
	reset_test_world();
	camera_picking();
	effect_lighting();
	sprite_precision();
	system_membership();
	order_kinds();
	cancel_active_leaf();
	construction_template();
	order_labels();
	exhaust_budget();
	fleet_command();
	ship_parity();
	system_generation();
	debug_shortcuts();
	unsupported_order();
	run_math_tests();
	shader_layout();
	pixel_lighting();
	light_budget();
	desktop_bounds();
	ui_font_fallback();
	selection_batches();
	generated_membership();
	system_search();
	shared_headers();
	destruction_phase();
	seeded_fleet_combat();
	std::cout << "Regression tests passed\n";
}
catch (const std::exception& error)
{
	std::cerr << "Regression failed: " << error.what() << '\n';
	return EXIT_FAILURE;
}
