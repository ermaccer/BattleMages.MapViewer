// BattleMages.MapViewer.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include "eMapLoader.h"
#include "eMapViewer.h"
#include <string>
#include <filesystem>
#include <shellapi.h>

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR    lpCmdLine, _In_ int       nCmdShow)
{
    AllocConsole();
    freopen("CONIN$", "r", stdin);
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);

    viewer.SetWorkingFolder(std::filesystem::current_path().wstring());
    viewer.Start(hInstance, nCmdShow);
    viewer.Process();
    viewer.Stop();
}
