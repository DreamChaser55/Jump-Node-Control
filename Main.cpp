#pragma once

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
		while (running)
		{
			const bool was_paused = paused;
			if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))	// process window messages
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);	// @ WndProc()
			}

			if (running && !paused)
			{
				ImGui_ImplDX11_NewFrame();
				ImGui_ImplWin32_NewFrame();

				Refresh_Input();

				ImGui::NewFrame();

				Process_Keyboard_Input();

				const auto now = std::chrono::steady_clock::now();
				if (was_paused || paused)
				{
					simulation.reset();
				}
				else
				{
					const int ticks = simulation.advance(duration_cast<nanoseconds>(now - previous));
					for (int tick = 0; tick < ticks; ++tick) Process_ECS();
				}
				previous = now;
				// Pick against the positions that this frame will display. Commands apply on the next tick.
				Process_Mouse_Input();
				Draw_Frame();

				Render();
			}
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
