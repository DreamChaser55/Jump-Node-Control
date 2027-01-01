#include "Functions.h"

void open_console()
{
	if (!AllocConsole()) return;
	FILE* stream = nullptr;
	freopen_s(&stream, "conin$", "r", stdin);
	freopen_s(&stream, "conout$", "w", stdout);
	freopen_s(&stream, "conout$", "w", stderr);
}

int WINAPI WinMain(_In_ HINSTANCE hInstance,
				   _In_opt_ HINSTANCE hPrevInstance,
				   _In_ LPSTR lpCmdLine,
				   _In_ int nShowCmd)
{
	const std::string_view option(lpCmdLine);
	const bool software_test = option == "--smoke-test";
	const bool smoke_test = software_test || option == "--smoke-test-hardware";
	if (!smoke_test && option != "--no-console") open_console();
	try
	{
		Application_Lifetime lifetime;
		Parse_data();
		if (smoke_test)
		{
			// Exercise the real startup and first frame without taking focus or capturing input.
			windowed = true;
			screen_resolution = {1280, 720};
			frame_pacing = {};
		}
		InitializeWindow(hInstance, smoke_test ? SW_HIDE : nShowCmd);
		// Hardware smoke tests create both devices. Only the interactive loop acquires them.
		if (!software_test) InitDirectInput(hInstance);
		InitializeDirect3d11App(software_test ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE);
		Initialize_game();
		if (smoke_test)
		{
			ImGui_ImplDX11_NewFrame();
			ImGui_ImplWin32_NewFrame();
			ImGui::NewFrame();
			simulate_tick();
			Draw_Frame();
			size_t peak = 0;
			for (const auto& layer : Drawing_Layers)
				peak = max({peak, layer.trianglelist_opaque.size(), layer.trianglelist_alpha.size(),
					layer.trianglelist_additive.size(), layer.linelist_opaque.size(), layer.linelist_additive.size()});
			std::cout << "Largest first-frame batch: " << peak << " vertices\n";
			Render();
			return EXIT_SUCCESS;
		}

		std::cout << NEWL + NEWL + "*** Entering main loop.. ***" + NEWL;
		Simulation_Clock simulation;
		auto previous = std::chrono::steady_clock::now();
		while (drain_window_messages())
		{
			if (paused || !window_focused)
			{
				check_win32(WaitMessage(), "WaitMessage");
				continue;
			}

			const auto now = std::chrono::steady_clock::now();
			auto elapsed = duration_cast<nanoseconds>(now - previous);
			previous = now;
			if (clock_interrupted)
			{
				simulation.reset();
				elapsed = nanoseconds{};
				clock_interrupted = false;
				Stopwatch_FPS_limit.restart();
			}

			ImGui_ImplDX11_NewFrame();
			ImGui_ImplWin32_NewFrame();
			Refresh_Input(elapsed);
			ImGui::NewFrame();
			update_camera_and_pointer();
			Process_Keyboard_Input();

			const int ticks = simulation.advance(elapsed);
			for (int tick = 0; tick < ticks; ++tick) simulate_tick();
			// Pick against the positions that this frame will display. Commands apply on the next tick.
			if (mouse.sample_valid) Process_Mouse_Buttons();
			Draw_Frame();
			Render();
		}
		std::cout << NEWL + "*** Main loop terminated. ***" + NEWL;
		return EXIT_SUCCESS;
	}
	catch (const std::exception& error)
	{
		if (smoke_test)
			std::cerr << error.what() << '\n';
		else
		{
			const int length = MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, nullptr, 0);
			wstring message(length, L'\0');
			MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, message.data(), length);
			MessageBoxW(nullptr, message.c_str(), L"Jump Node Control", MB_OK | MB_ICONERROR);
		}
		return EXIT_FAILURE;
	}
}
