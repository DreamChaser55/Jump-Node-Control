#include "Engine.h"

extern "C" {
	_declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
}

int number_of_active_lights = 0;
int dropped_lights = 0;

ComPtr<ID3D11Device> D3D11_Device;
ComPtr<ID3D11DeviceContext> D3D11_Device_Context;
ComPtr<IDXGISwapChain> SwapChain;
ComPtr<ID3D11RenderTargetView> BackBuffer_RTV;
ComPtr<ID3D11DepthStencilState> pDepthdisabledStencilState;
ComPtr<ID3D11InputLayout> D3D11_Vertex_Layout;
ComPtr<ID3D11VertexShader> D3D11_Vertex_Shader;
ComPtr<ID3D11PixelShader> D3D11_Pixel_Shader;
ComPtr<ID3D11Buffer> D3D11_PS_Constant_Buffer;
ComPtr<ID3D11Buffer> D3D11_VS_Constant_Buffer;
ComPtr<ID3D11BlendState> Blend_Add;
ComPtr<ID3D11BlendState> Blend_Alpha;
ComPtr<ID3D11RasterizerState> NonecullMode;
ComPtr<ID3D11SamplerState> TextureSamplerState;
ComPtr<ID3D11Buffer> VertexBuffer;
ComPtr<ID3D11Buffer> IndexBuffer;
ComPtr<IDirectInput8> DirectInput;

unordered_map<string, Texture_Atlas_Subrect*> name_texture_atlas_subrect_map;
unordered_map<string, Animation*> name_animation_map;

Stopwatch Stopwatch_FPS_limit;
Stopwatch Second;

HWND hwnd = nullptr;
HINSTANCE window_class_instance = nullptr;
bool imgui_win32_ready = false;
bool imgui_dx11_ready = false;
bool window_focused = true;
bool clock_interrupted = false;

Vector2i screen_resolution;
bool windowed;
bool running = true;
bool paused = false;
bool debug = true;
bool show_demo_window = false;
double camera_scrolling_speed;
double camera_smoothing_factor;
const vector<Vector2d> collision_square{Vector2d(0.5, 0.5), Vector2d(0.5, -0.5), Vector2d(-0.5, -0.5), Vector2d(-0.5, 0.5)};

float average_fps;
Frame_Pacing frame_pacing;
nanoseconds average_frame_time;
std::deque<nanoseconds> past_frametimes;

int num_of_systems;
Vector2d galaxy_size;
vector<string> greek_letter_names;
vector<string> constellations;

Camera camera;
Sprite background_sprite;
Linelist jump_node_lines{Colors::Aquamarine, Draw_Layer::Background_and_Universe, Blend_Mode::Opaque};

vector<Drawing_Layer> Drawing_Layers(6);

std::deque<Texture_Atlas> Texture_Atlases;
std::deque<Texture_Animated> Animated_Textures;
std::deque<Texture_Atlas_Subrect> Texture_Atlas_Subrects;
std::deque<Animation> Animations;

PS_Constant_Buffer pixel_shader_constants{};
Mouse mouse;
Keyboard keyboard;

void check_hresult(HRESULT result, std::string_view operation)
{
	if (FAILED(result))
		throw std::runtime_error(std::format("{} failed (HRESULT 0x{:08X})", operation, static_cast<unsigned>(result)));
}

void check_win32(BOOL success, const char* operation)
{
	if (!success)
	{
		const auto code = GetLastError();
		throw std::runtime_error(std::format("{} failed (Win32 error {})", operation, code));
	}
}

// Fit the outer frame, then use the resulting client dimensions for rendering and input.
RECT fit_window(Vector2i& client, RECT work, RECT frame)
{
	const long border_x = frame.right - frame.left;
	const long border_y = frame.bottom - frame.top;
	const long available_x = work.right - work.left, available_y = work.bottom - work.top;
	if (available_x <= border_x || available_y <= border_y)
		throw std::runtime_error("Desktop work area is too small for a game window");
	client.x = min(client.x, int(available_x - border_x));
	client.y = min(client.y, int(available_y - border_y));
	const long width = client.x + border_x, height = client.y + border_y;
	const long left = work.left + (available_x - width) / 2;
	const long top = work.top + (available_y - height) / 2;
	return {left, top, left + width, top + height};
}

void InitializeWindow(HINSTANCE instance, int show)
{
	WNDCLASSEX wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = instance;
	wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
	wc.lpszClassName = WndClassName;
	wc.hIconSm = wc.hIcon;
	check_win32(RegisterClassEx(&wc) != 0, "RegisterClassEx");
	window_class_instance = instance;

	RECT bounds{0, 0, screen_resolution.x, screen_resolution.y};
	if (windowed)
	{
		RECT work{}, frame{};
		check_win32(SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0), "Read desktop work area");
		check_win32(AdjustWindowRectEx(&frame, game_window_style, FALSE, 0), "AdjustWindowRectEx");
		bounds = fit_window(screen_resolution, work, frame);
	}
	hwnd = CreateWindowEx(0, WndClassName, L"Jump Node Control", game_window_style, bounds.left, bounds.top,
		bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr, instance, nullptr);
	check_win32(hwnd != nullptr, "CreateWindowEx");
	ShowWindow(hwnd, show == SW_SHOWMAXIMIZED ? SW_SHOWNORMAL : show);
	check_win32(UpdateWindow(hwnd), "UpdateWindow");
}

void InitDirectInput(HINSTANCE instance)
{
	check_hresult(DirectInput8Create(instance, DIRECTINPUT_VERSION, IID_IDirectInput8,
		reinterpret_cast<void**>(DirectInput.GetAddressOf()), nullptr), "DirectInput8Create");

	check_hresult(DirectInput->CreateDevice(GUID_SysKeyboard, keyboard.DIKeyboard.GetAddressOf(), nullptr), "Create keyboard");
	check_hresult(keyboard.DIKeyboard->SetDataFormat(&c_dfDIKeyboard), "Keyboard SetDataFormat");
	check_hresult(keyboard.DIKeyboard->SetCooperativeLevel(hwnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE),
		"Keyboard SetCooperativeLevel");
	check_hresult(DirectInput->CreateDevice(GUID_SysMouse, mouse.DIMouse.GetAddressOf(), nullptr), "Create mouse");
	check_hresult(mouse.DIMouse->SetDataFormat(&c_dfDIMouse), "Mouse SetDataFormat");
	check_hresult(mouse.DIMouse->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND),
		"Mouse SetCooperativeLevel");
}

// Each stage can fail independently. Shut down only completed stages, in dependency order.
void CleanUp()
{
	if (imgui_dx11_ready) ImGui_ImplDX11_Shutdown();
	if (imgui_win32_ready) ImGui_ImplWin32_Shutdown();
	imgui_dx11_ready = imgui_win32_ready = false;
	if (ImGui::GetCurrentContext()) ImGui::DestroyContext();

	if (mouse.DIMouse) mouse.DIMouse->Unacquire();
	if (keyboard.DIKeyboard) keyboard.DIKeyboard->Unacquire();
	mouse.DIMouse.Reset();
	keyboard.DIKeyboard.Reset();
	DirectInput.Reset();

	if (SwapChain && !windowed) SwapChain->SetFullscreenState(FALSE, nullptr);
	if (D3D11_Device_Context) D3D11_Device_Context->ClearState();
	name_texture_atlas_subrect_map.clear();
	name_animation_map.clear();
	Texture_Atlas_Subrects.clear();
	Animations.clear();
	Texture_Atlases.clear();
	Animated_Textures.clear();

	BackBuffer_RTV.Reset();
	VertexBuffer.Reset();
	IndexBuffer.Reset();
	D3D11_VS_Constant_Buffer.Reset();
	D3D11_PS_Constant_Buffer.Reset();
	D3D11_Vertex_Shader.Reset();
	D3D11_Pixel_Shader.Reset();
	D3D11_Vertex_Layout.Reset();
	Blend_Add.Reset();
	Blend_Alpha.Reset();
	NonecullMode.Reset();
	TextureSamplerState.Reset();
	pDepthdisabledStencilState.Reset();
	SwapChain.Reset();
	if (D3D11_Device_Context) D3D11_Device_Context->Flush();
	D3D11_Device_Context.Reset();
	D3D11_Device.Reset();

	if (hwnd) DestroyWindow(hwnd);
	hwnd = nullptr;
	if (window_class_instance) UnregisterClass(WndClassName, window_class_instance);
	window_class_instance = nullptr;
}

Frame_Pacing frame_pacing_for(double cap, const string& source)
{
	if (!std::isfinite(cap)) throw std::runtime_error(source + ": invalid fps_cap");
	if (cap == 0) return {};
	if (cap < 0) return {Frame_Mode::VSync};

	// The interval must fit in signed nanoseconds. 2^63 is the first unrepresentable count.
	if (cap <= nanoseconds_per_second / 0x1p63 || cap > nanoseconds_per_second)
		throw std::runtime_error(source + ": fps_cap is outside the supported timer range");
	return {Frame_Mode::Limited, nanoseconds{static_cast<int64_t>(nanoseconds_per_second / cap)}};
}

void Parse_data(const fs::path& settings_path,
				const fs::path& stars_path)
{
	const auto settings = read_json(settings_path);
	const auto source = path_text(settings_path);
	auto positive_int = [&](const char* key) {
		if (!settings.HasMember(key) || !settings[key].IsInt() || settings[key].GetInt() <= 0)
			throw std::runtime_error(source + ": expected a positive integer for " + key);
		return settings[key].GetInt();
	};
	auto number = [&](const char* key) {
		if (!settings.HasMember(key) || !settings[key].IsNumber() || !std::isfinite(settings[key].GetDouble()))
			throw std::runtime_error(source + ": expected a finite number for " + key);
		return settings[key].GetDouble();
	};

	Vector2i resolution{positive_int("screen_resolution.x"), positive_int("screen_resolution.y")};
	if (resolution.x > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || resolution.y > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
		throw std::runtime_error(source + ": screen_resolution exceeds the Direct3D texture limit");
	if (!settings.HasMember("windowed") || !settings["windowed"].IsBool())
		throw std::runtime_error(source + ": expected a boolean for windowed");
	const auto pacing = frame_pacing_for(number("fps_cap"), source);
	const auto scroll_speed = number("camera_scrolling_speed");
	const auto smoothing = number("camera_smoothing_factor");
	if (smoothing < 1) throw std::runtime_error(source + ": camera_smoothing_factor must be at least one");
	const auto system_count = positive_int("num_of_systems");

	const auto stars = read_json(stars_path);
	const auto star_source = path_text(stars_path);
	auto names = [&](const char* key) {
		if (!stars.HasMember(key) || !stars[key].IsArray() || stars[key].Empty())
			throw std::runtime_error(star_source + ": expected a nonempty array for " + key);
		vector<string> result;
		for (const auto& name : stars[key].GetArray())
		{
			if (!name.IsString() || !name.GetStringLength())
				throw std::runtime_error(star_source + ": invalid name in " + key);
			result.emplace_back(name.GetString());
		}
		return result;
	};
	auto new_greek_letters = names("magnitudes");
	auto new_constellations = names("constellations");

	// Commit both files together so failed validation leaves the previous configuration intact.
	screen_resolution = resolution;
	windowed = settings["windowed"].GetBool();
	frame_pacing = pacing;
	camera_scrolling_speed = scroll_speed;
	camera_smoothing_factor = smoothing;
	num_of_systems = system_count;
	greek_letter_names = std::move(new_greek_letters);
	constellations = std::move(new_constellations);
}

// ImGui receives keyboard events from Win32. DirectInput supplies the relative mouse.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

void interrupt_frame_clock()
{
	clock_interrupted = true;
	keyboard.invalidate();
	mouse.invalidate();
	if (keyboard.DIKeyboard) keyboard.DIKeyboard->Unacquire();
	if (mouse.DIMouse) mouse.DIMouse->Unacquire();
}

bool drain_window_messages()
{
	MSG message{};
	while (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if (message.message == WM_QUIT)
		{
			running = false;
			break;
		}
		TranslateMessage(&message);
		DispatchMessage(&message);
	}
	return running;
}

LRESULT CALLBACK WndProc(HWND window, UINT message, WPARAM key, LPARAM flags)
{
	if (imgui_win32_ready && ((message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
		message == WM_KILLFOCUS || message == WM_SETFOCUS))
		ImGui_ImplWin32_WndProcHandler(window, message, key, flags);

	switch (message)
	{
	case WM_SYSCOMMAND:
		if ((key & 0xFFF0) == SC_SIZE || (key & 0xFFF0) == SC_MAXIMIZE) return 0;
		break;
	case WM_CLOSE:
		// The lifetime owner releases the swap chain before destroying its window.
		running = false;
		return 0;
	case WM_DESTROY:
		hwnd = nullptr;
		running = false;
		PostQuitMessage(0);
		return 0;
	case WM_KILLFOCUS:
		window_focused = false;
		interrupt_frame_clock();
		return 0;
	case WM_SETFOCUS:
		window_focused = true;
		clock_interrupted = true;
		return 0;
	case WM_SYSKEYDOWN:
		if (key == VK_F4 && (flags & (1L << 29))) return SendMessage(window, WM_CLOSE, 0, 0);
		break;
	case WM_KEYDOWN:
		if (flags & (1L << 30)) break; // Ignore auto-repeat for one-shot window commands.
		if (key == VK_ESCAPE) return SendMessage(window, WM_CLOSE, 0, 0);
		if (key == VK_SPACE && paused)
		{
			paused = false;
			clock_interrupted = true;
			return 0;
		}
		if (key == 'P' && window_focused && !paused && (!imgui_win32_ready || !ImGui::GetIO().WantCaptureKeyboard))
		{
			paused = true;
			interrupt_frame_clock();
			return 0;
		}
		break;
	}
	return DefWindowProc(window, message, key, flags);
}

void Camera::Step()
{
	target_world_units_per_pixel = bounded_zoom(target_world_units_per_pixel);
	const double fraction = 1.0 / camera_smoothing_factor;
	position += (target_position - position) * fraction;
	const auto next = std::lerp(get_zoom(), target_world_units_per_pixel, fraction);
	set_zoom(next == get_zoom() ? target_world_units_per_pixel : next);
}

void Mouse::invalidate()
{
	current_state = {};
	wheel_turns = 0;
	sample_valid = false;
	drag_origin.reset();
	for (Key* key : Key_ptrs) key->invalidate();
	if (ImGui::GetCurrentContext()) ImGui::GetIO().ClearInputMouse();
}

void Mouse::Refresh_Key_State(nanoseconds elapsed)
{
	if (!DIMouse || FAILED(DIMouse->Acquire()) || FAILED(DIMouse->GetDeviceState(sizeof(current_state), &current_state)))
		return invalidate();

	if (!sample_valid) current_state.lX = current_state.lY = current_state.lZ = 0;
	sample_valid = true;
	for (Key* key : Key_ptrs)
		key->sample((current_state.rgbButtons[key->code] & 0x80) != 0, elapsed);
	wheel_turns = -float(current_state.lZ) / WHEEL_DELTA;
}

void Mouse::Refresh_Movement()
{
	const Vector2f half{screen_resolution.x * 0.5f, screen_resolution.y * 0.5f};
	screen_position_in_pixels.x = clamp(screen_position_in_pixels.x + current_state.lX * sensitivity, -half.x, half.x);
	screen_position_in_pixels.y = clamp(screen_position_in_pixels.y - current_state.lY * sensitivity, -half.y, half.y);
	screen_position_normalized = {screen_position_in_pixels.x / half.x, screen_position_in_pixels.y / half.y};
	screen_position_for_imgui = ScreenPixelToImguiCoords(screen_position_in_pixels);

	// Send the position before the buttons that use it, in the same ImGui frame.
	auto& io = ImGui::GetIO();
	io.AddMousePosEvent(screen_position_for_imgui.x, screen_position_for_imgui.y);
	for (Key* key : Key_ptrs) io.AddMouseButtonEvent(key->code, key->pressed_down);
	if (wheel_turns != 0) io.AddMouseWheelEvent(0, -wheel_turns);
}

void Mouse::update_world_position()
{
	world_position = ScreenPixelToWorld(screen_position_in_pixels);
}

void Keyboard::invalidate()
{
	std::fill(std::begin(current_state), std::end(current_state), BYTE{});
	for (Key* key : Key_ptrs) key->invalidate();
}

void Keyboard::Refresh_Key_State(nanoseconds elapsed)
{
	if (!DIKeyboard || FAILED(DIKeyboard->Acquire()) || FAILED(DIKeyboard->GetDeviceState(sizeof(current_state), current_state)))
		return invalidate();
	for (Key* key : Key_ptrs) key->sample((current_state[key->code] & 0x80) != 0, elapsed);
}
