#include "Functions.h"

int WINAPI WinMain(_In_ HINSTANCE hInstance,		// **** Main Windows function **** //
				   _In_opt_ HINSTANCE hPrevInstance,
				   _In_ LPSTR lpCmdLine,
				   _In_ int nShowCmd)
{
	AllocConsole();	// initialize console window

	FILE* fptr1;
	FILE* fptr2;
	FILE* fptr3;

	freopen_s(&fptr1, "conin$", "r", stdin);
	freopen_s(&fptr2, "conout$", "w", stdout);
	freopen_s(&fptr3, "conout$", "w", stderr);

	if (fptr1 == nullptr) MessageBox(0, L"Console Initialization Failed: stdin", L"Error", MB_OK);
	if (fptr2 == nullptr) MessageBox(0, L"Console Initialization Failed: stdout", L"Error", MB_OK);
	if (fptr3 == nullptr) MessageBox(0, L"Console Initialization Failed: stderr", L"Error", MB_OK);

	try
	{
		Application_Lifetime lifetime;
		Parse_data();
		InitializeWindow(hInstance, nShowCmd, screen_resolution.x, screen_resolution.y);
		InitDirectInput(hInstance);
		InitializeDirect3d11App();
		Initialize_game();

		print(runtime(NEWL + NEWL + "*** Entering main loop.. ***" + NEWL));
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
			for (int tick = 0; tick < ticks; ++tick) Process_ECS();
			// Pick against the positions that this frame will display. Commands apply on the next tick.
			if (mouse.sample_valid) Process_Mouse_Buttons();
			Draw_Frame();
			Render();
		}
		print(runtime(NEWL + "*** Main loop terminated. ***" + NEWL));
		return EXIT_SUCCESS;
	}
	catch (const std::exception& error)
	{
		MessageBoxA(nullptr, error.what(), "Jump Node Control", MB_OK | MB_ICONERROR);
		return EXIT_FAILURE;
	}
}
