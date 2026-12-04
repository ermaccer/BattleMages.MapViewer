#include "eMapViewer.h"
#include <filesystem>
#include <fstream>
#include "imgui/imgui_impl_dx9.h"
#include "imgui/imgui_impl_win32.h"
#include <d3dx9.h>
#include "image.h"
#include "Common.h"
#include "lodepng.h"
#include "font.h"
#include <fileapi.h>
#include <filesystem>
#include "xml/pugixml.hpp"

eMapViewer viewer;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

void changeEndSHORT(short* value)
{
	*value = (*value & 0x00FFU) << 8 | (*value & 0xFF00U) >> 8;
}

const char* szGridModes[GM_Total] = {
	"Tiles",
	"Heightmap",
	"Colormap",
	"Passmap",
	"Passmap Design",
	"Watermap",
};

int GetGridMode(const char* mode)
{
	for (int i = 0; i < GM_Total; i++)
	{
		if (strcmp(mode, szGridModes[i]) == 0)
		{
			return i;
			break;
		}
	}
	return -1;
}

eMapViewer::eMapViewer()
{
	m_strCurWorkingFolder = L"";
	m_d3d9 = nullptr;
	m_device = nullptr;
	m_nResX = GetSystemMetrics(SM_CXSCREEN);
	m_nResY = GetSystemMetrics(SM_CYSCREEN);
	m_presentationParams.BackBufferWidth = m_nResX;
	m_presentationParams.BackBufferHeight = m_nResY;
	m_hWnd = 0;

	ZeroMemory(&TheCamera, sizeof(Camera));

	TheCamera = {};
	m_bDeviceLost = false;
	TheCamera.camSpeed = 1250.0f;
	TheCamera.camRotSpeed = 0.5f;

	strcpy(szCurrentGridMode, szGridModes[0]);
}

IDirect3DDevice9* eMapViewer::GetDevice()
{
	return m_device;
}

void eMapViewer::SetWorkingFolder(std::wstring path)
{
	m_strCurWorkingFolder = path;
	SwitchToWorkingFolder();
}

void eMapViewer::SwitchToWorkingFolder()
{
	std::filesystem::current_path(m_strCurWorkingFolder);
}

void eMapViewer::SetStatusText(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	vsprintf(szStatusText, fmt, args);

	va_end(args);
	printf("Status: %s\n", szStatusText);
}

LRESULT WINAPI eMapViewer::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam))
		return true;

	switch (message)
	{
	case WM_KILLFOCUS:
		viewer.m_bIsFocused = false;
		break;
	case WM_SETFOCUS:
		viewer.m_bIsFocused = true;
		break;
	case WM_LBUTTONDOWN:
		if (!viewer.ImGuiWantsMouse())
		{
			viewer.TheCamera.mouseLeft = true;
		}
		return 0;
	case WM_LBUTTONUP:
		if (!viewer.ImGuiWantsMouse())
			viewer.TheCamera.mouseLeft = false;
		return 0;
	case WM_RBUTTONDOWN:
		if (!viewer.ImGuiWantsMouse())
			viewer.TheCamera.mouseRight = true;
		return 0;
	case WM_RBUTTONUP:
		if (!viewer.ImGuiWantsMouse())
			viewer.TheCamera.mouseRight = false;
		return 0;
	case WM_MBUTTONDOWN:
		if (!viewer.ImGuiWantsMouse())
			viewer.TheCamera.mouseMiddle = true;
		return 0;
	case WM_MBUTTONUP:
		if (!viewer.ImGuiWantsMouse())
			viewer.TheCamera.mouseMiddle = false;
		return 0;
	case WM_MOUSEWHEEL:
		return 0;
	case WM_MOUSEMOVE: 
		if (!viewer.ImGuiWantsMouse())
		{
			int mx = (short)LOWORD(lParam);
			int my = (short)HIWORD(lParam);
			int dx = mx - viewer.TheCamera.mouseX;
			int dy = my - viewer.TheCamera.mouseY;
			viewer.TheCamera.mouseX = mx;
			viewer.TheCamera.mouseY = my;
			if (viewer.TheCamera.mouseRight) {
				viewer.TheCamera.rot.Y += dx * -viewer.TheCamera.camRotSpeed;
				viewer.TheCamera.rot.X += dy * viewer.TheCamera.camRotSpeed;
			}
		}
		return 0;
	case WM_CLOSE:
		DestroyWindow(hWnd);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	case WM_SIZE:
		if (wParam == SIZE_MINIMIZED)
			return 0;
		viewer.g_ResizeWidth = (UINT)LOWORD(lParam); 
		viewer.g_ResizeHeight = (UINT)HIWORD(lParam);
		return 0;
	case WM_KEYDOWN:
		return 0;
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}

	return FALSE;
}

void eMapViewer::Start(HINSTANCE hInstance, int nCmdShow)
{
	WNDCLASSEX wc;
	ZeroMemory(&wc, sizeof(WNDCLASSEX));
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.hInstance = hInstance;
	wc.lpszClassName = L"MapViewer";
	wc.lpfnWndProc = WndProc;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);

	RegisterClassEx(&wc);

	RECT rc = { 0, 0, m_nResX, m_nResY };
	AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_OVERLAPPEDWINDOW);

	m_hWnd = CreateWindowEx(WS_EX_OVERLAPPEDWINDOW,
		wc.lpszClassName,
		L"Map Viewer",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		rc.right - rc.left,
		rc.bottom - rc.top,
		NULL,
		NULL,
		hInstance,
		NULL);

	Start3D();

	ShowWindow(m_hWnd, nCmdShow);
	UpdateWindow(m_hWnd);
	StartImGui();

}

void eMapViewer::Start3D()
{
	m_d3d9 = Direct3DCreate9(D3D_SDK_VERSION);

	if (!m_d3d9)
		return;

	ZeroMemory(&m_presentationParams, sizeof(D3DPRESENT_PARAMETERS));

	m_presentationParams.BackBufferFormat = D3DFMT_UNKNOWN;
	m_presentationParams.BackBufferCount = 1;
	m_presentationParams.MultiSampleType = D3DMULTISAMPLE_NONE;
	m_presentationParams.MultiSampleQuality = NULL;
	m_presentationParams.SwapEffect = D3DSWAPEFFECT_DISCARD;
	m_presentationParams.hDeviceWindow = m_hWnd;
	m_presentationParams.Windowed = TRUE;
	m_presentationParams.EnableAutoDepthStencil = TRUE;
	m_presentationParams.AutoDepthStencilFormat = D3DFMT_D24S8;
	m_presentationParams.Flags = NULL;
	m_presentationParams.FullScreen_RefreshRateInHz = 0;
	m_presentationParams.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

	HRESULT hResult = m_d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_hWnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &m_presentationParams, &m_device);

	if (FAILED(hResult))
	{
		HRESULT hResult = m_d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, m_hWnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &m_presentationParams, &m_device);
		if (FAILED(hResult))
		{
			m_d3d9->Release();
			m_d3d9 = nullptr;
			return;
		}
	}

	SetupMatrix();
}

void eMapViewer::StartImGui()
{
	ImGui::CreateContext();
	ImGui_ImplWin32_Init(m_hWnd);
	ImGui_ImplDX9_Init(m_device);
	m_bImGuiInit = true;
	ImGui_SetStyle();
}

void eMapViewer::ImGui_SetStyle()
{
	ImGuiStyle* style = &ImGui::GetStyle();
	style->WindowRounding = 6.0f;
	style->ItemSpacing = ImVec2(7, 5.5);
	style->FrameRounding = 2.0f;
	style->FramePadding = ImVec2(6, 4.25);

	for (int i = 0; i < ImGuiCol_COUNT; i++)
	{
		ImVec4 col = style->Colors[i];
		style->Colors[i] = { col.z, col.y, col.x, col.w };
	}

	ImGui_ReloadFont();
}

void eMapViewer::ImGui_ReloadFont()
{
	float fontSize = 16.0f;
	float fMenuScale = 1.0f;
	ImGuiStyle* style = &ImGui::GetStyle();
	ImGuiIO& io = ImGui::GetIO();
	io.Fonts->Clear();
	io.Fonts->AddFontFromMemoryCompressedTTF(Font_compressed_data, Font_compressed_size, fontSize * fMenuScale);
	io.Fonts->Build();

	ImGui_ImplDX9_InvalidateDeviceObjects();

	if (m_bFontReload)
		m_bFontReload = false;
}

void eMapViewer::WorldToScreen(Vector* in, Vector* out)
{
	D3DVIEWPORT9 vp;
	m_device->GetViewport(&vp);

	XMFLOAT4X4 projF, viewF;
	m_device->GetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&projF);
	m_device->GetTransform(D3DTS_VIEW, (D3DMATRIX*)&viewF);

	XMMATRIX proj = XMLoadFloat4x4(&projF);
	XMMATRIX view = XMLoadFloat4x4(&viewF);
	XMMATRIX world = XMMatrixIdentity();

	XMVECTOR worldPos = XMVectorSet(in->X, in->Y, in->Z, 1.0f);
	XMVECTOR screenPos = XMVector3Project(worldPos, (float)vp.X, (float)vp.Y, (float)vp.Width, (float)vp.Height, vp.MinZ, vp.MaxZ, proj, view, world);

	XMFLOAT3 screen;
	XMStoreFloat3(&screen, screenPos);

	out->X = screen.x;
	out->Y = screen.y;
	out->Z = screen.z;
}

void eMapViewer::FocusCameraAtPoint(Vector point)
{
	float distance = 200.0f;
	float lookDownAngle = -25.0f;

	float radX = lookDownAngle * XM_PI / 180.0f;
	float dirX = point.X - TheCamera.pos.X;
	float dirZ = point.Z - TheCamera.pos.Z;

	TheCamera.rot.Y = atan2f(-dirX, -dirZ) * 180.0f / XM_PI;
	TheCamera.rot.X = lookDownAngle;

	float radY = TheCamera.rot.Y * XM_PI / 180.0f;

	TheCamera.pos.X = point.X - cosf(radX) * sinf(radY) * distance;
	TheCamera.pos.Y = point.Y - sinf(radX) * distance;
	TheCamera.pos.Z = point.Z - cosf(radX) * cosf(radY) * distance;
}

float eMapViewer::GetDeltaTime()
{
	if (!m_bImGuiInit)
		return 1.0f / 60.0f;
	return 1.0f / ImGui::GetIO().Framerate;
}

void eMapViewer::Process()
{
	MSG msg;
	while (true)
	{
		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
				return;
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		Render3D();
	}

}

void eMapViewer::ProcessImGui()
{
	ProcessViewerMouse();
	DrawWorldNodeNames();

	DrawMainBar();
	DrawMapInfo();
	DrawGridEditor();
	DrawWorldNodeList();
	DrawWorldObjectList();
}

void eMapViewer::Render3D()
{
	if (!m_device)
		return;

	HRESULT hr = 0;

	if (m_bDeviceLost)
	{
		hr = m_device->TestCooperativeLevel();
		if (hr == D3DERR_DEVICELOST)
		{
			Sleep(10);
		}
		if (hr == D3DERR_DEVICENOTRESET)
		{
			ResetDevice();
			m_bDeviceLost = false;
		}



	}

	if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
	{
		m_presentationParams.BackBufferWidth = g_ResizeWidth;
		m_presentationParams.BackBufferHeight = g_ResizeHeight;
		g_ResizeWidth = g_ResizeHeight = 0;
		ResetDevice();
	}

	m_device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(128, 128, 128), 1.0f, NULL);
	m_device->BeginScene();

	XMFLOAT4X4 projF;
	XMStoreFloat4x4(&projF, m_projectionMatrix);
	m_device->SetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&projF);

	XMMATRIX world = XMMatrixIdentity();
	XMFLOAT4X4 worldF;
	XMStoreFloat4x4(&worldF, world);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);

	ProcessCamera();

	RenderMap();


	RenderImGui();

	m_device->EndScene();
	m_device->Present(nullptr, nullptr, nullptr, nullptr);
}

void eMapViewer::RenderMap()
{
	RenderHeightMap();
	RenderFakeBlending();

	RenderWaterMap();
	RenderPassMap(false);
	RenderPassMap(true);
	RenderSelection();

	RenderTileGrid();
	RenderWorldNodes();
	RenderWorldObjects();
}

void eMapViewer::RenderImGui()
{
	if (m_bFontReload)
		ImGui_ReloadFont();

	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	ProcessImGui();
	ImGui::EndFrame();
	ImGui::Render();
	ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
}

void eMapViewer::ResetDevice()
{
	ImGui_ImplDX9_InvalidateDeviceObjects();
	HRESULT hr = m_device->Reset(&m_presentationParams);
	if (hr == D3DERR_INVALIDCALL)
		IM_ASSERT(0);
	SetupMatrix();
	ImGui_ImplDX9_CreateDeviceObjects();
}

void eMapViewer::Stop()
{
	DestroyHeightMapMesh();
	DestroyTileGridMesh();
	DestroyFakeBlending();
	DestroySelectionMesh();
	DestroyPassMapMesh(false);
	DestroyPassMapMesh(true);
	DestroyColorMap();
	UnloadTileTextures();
	//modelLoader.UnloadModels();

	ImGui_ImplDX9_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	if (m_device)
	{ 
		m_device->Release(); 
		m_device = nullptr;
	}

	if (m_d3d9) 
	{ 
		m_d3d9->Release(); 
		m_d3d9 = nullptr; 
	}

	if (m_hWnd)
	{
		DestroyWindow(m_hWnd);
		m_hWnd = NULL;
	}
}

void eMapViewer::SetupMatrix()
{
	float aspectRatio = static_cast<float>(m_presentationParams.BackBufferWidth) / static_cast<float>(m_presentationParams.BackBufferHeight);

	m_projectionMatrix = XMMatrixPerspectiveFovRH(XM_PI / 4.0f, aspectRatio, 0.1f * MAP_BASESCALE, 1000.0f * MAP_BASESCALE);
}

void eMapViewer::ProcessCamera()
{
	if (!m_bIsFocused)
		return;

	float radX = TheCamera.rot.X * XM_PI / 180.0f;
	float radY = TheCamera.rot.Y * XM_PI / 180.0f;

	XMVECTOR forward = XMVector3Normalize(XMVectorSet(cosf(radX) * sinf(radY),sinf(radX),cosf(radX) * cosf(radY),0.0f));
	static XMVECTOR defaultUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	static XMVECTOR defaultForward = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);

	XMVECTOR rightDir = XMVector3Normalize(XMVector3Cross(forward, defaultUp));


	XMFLOAT3 fwd3;
	XMFLOAT3 right3;
	
	
	XMStoreFloat3(&fwd3, forward);
	XMStoreFloat3(&right3, rightDir);

	Vector fwd = { fwd3.x, fwd3.y, fwd3.z };
	Vector right = { right3.x, right3.y, right3.z };


	float delta = GetDeltaTime();
	float speed = TheCamera.camSpeed;
	if (!(ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantCaptureMouse))
	{
		if (GetAsyncKeyState('W'))
			TheCamera.pos += fwd * delta * speed;


		if (GetAsyncKeyState('S'))
			TheCamera.pos -= fwd * delta * speed;

		if (GetAsyncKeyState('D'))
			TheCamera.pos += right * delta * speed;

		if (GetAsyncKeyState('A'))
			TheCamera.pos -= right * delta * speed;

		if (GetAsyncKeyState('Q'))
			TheCamera.pos.Y += delta * speed;

		if (GetAsyncKeyState('E'))
			TheCamera.pos.Y -= delta * speed;
	}



	XMVECTOR pos = XMVectorSet(TheCamera.pos.X, TheCamera.pos.Y, TheCamera.pos.Z, 0.0);
	XMVECTOR target = XMVectorAdd(pos, forward);


	XMMATRIX view = XMMatrixLookAtRH(pos, target, defaultUp);
	XMFLOAT4X4 viewF;
	XMStoreFloat4x4(&viewF, view);
	m_device->SetTransform(D3DTS_VIEW, (D3DMATRIX*)&viewF);
}

void eMapViewer::ProcessViewerMouse()
{
	switch (m_nMouseMode)
	{
	case MM_Select:
		ProcessMouseSelect();
		break;
	case MM_Brush:
		ProcessMouseBrush();
		break;
	default:
		break;
	}
}

void eMapViewer::ProcessMouseSelect()
{
	if (ImGui::GetIO().WantCaptureMouse)
		return;
}

void eMapViewer::ProcessMouseBrush()
{
	if (ImGui::GetIO().WantCaptureMouse)
		return;

	m_brushTiles.clear();
	m_bBrushHit = false;

	ImVec2 mouse = ImGui::GetMousePos();

	D3DVIEWPORT9 vp;
	m_device->GetViewport(&vp);

	XMFLOAT4X4 projF, viewF;
	m_device->GetTransform(D3DTS_PROJECTION, (D3DMATRIX*)&projF);
	m_device->GetTransform(D3DTS_VIEW, (D3DMATRIX*)&viewF);

	XMMATRIX proj = XMLoadFloat4x4(&projF);
	XMMATRIX view = XMLoadFloat4x4(&viewF);
	XMMATRIX world = XMMatrixIdentity();

	XMVECTOR screenNear = XMVectorSet(mouse.x, mouse.y, 0.0f, 1.0f);
	XMVECTOR screenFar = XMVectorSet(mouse.x, mouse.y, 1.0f, 1.0f);

	XMVECTOR rayOrigin = XMVector3Unproject(screenNear, (float)vp.X, (float)vp.Y, (float)vp.Width, (float)vp.Height, vp.MinZ, vp.MaxZ, proj, view, world);
	XMVECTOR rayEnd = XMVector3Unproject(screenFar, (float)vp.X, (float)vp.Y, (float)vp.Width, (float)vp.Height, vp.MinZ, vp.MaxZ, proj, view, world);
	XMVECTOR rayDir = XMVector3Normalize(XMVectorSubtract(rayEnd, rayOrigin));

	XMFLOAT3 origin3, dir3;
	XMStoreFloat3(&origin3, rayOrigin);
	XMStoreFloat3(&dir3, rayDir);

	float brushSize = m_fBrushSize;

	if (!m_bBrushIsCircle && !(m_nBrushMode == HBM_Passmap || m_nBrushMode == HBM_PassmapDesign))
	{
		if (brushSize < 1.0f)
			brushSize = 1.0f;
	}

	for (float t = 1.0f; t < 10000.0f; t += 5.0f)
	{
		float px = origin3.x + dir3.x * t;
		float py = origin3.y + dir3.y * t;
		float pz = origin3.z + dir3.z * t;
		float terrainY = GetHeightmapPoint(px, pz);

		if (py <= terrainY)
		{
			m_nBrushHitX = px;
			m_nBrushHitZ = pz;
			m_bBrushHit = true;
			break;
		}
	}

	if (!m_bBrushHit)
		return;

	int gridSize = map.GetGridSize();
	int mapSize = map.GetMapSize();
	float tileSize = (float)mapSize / (float)gridSize * MAP_BASESCALE;
	int centerTileX = (int)(m_nBrushHitX / tileSize);
	int centerTileZ = (int)(m_nBrushHitZ / tileSize);
	int half = (int)brushSize / 2;


	if (m_bBrushIsCircle)
	{
		float radius = brushSize / 2.0f;
		for (int z = centerTileZ - half - 1; z <= centerTileZ + half + 1; z++)
		{
			for (int x = centerTileX - half - 1; x <= centerTileX + half + 1; x++)
			{
				if (x < 0 || x >= gridSize || z < 0 || z >= gridSize)
					continue;
				float dx = (float)(x - centerTileX);
				float dz = (float)(z - centerTileZ);
				if (!(((int)brushSize) & 1))
				{
					dx += 0.5f;
					dz += 0.5f;
				}
				if (dx * dx + dz * dz <= radius * radius)
					m_brushTiles.insert(z * gridSize + x);
			}
		}
	}
	else
	{
		int minX = centerTileX - half;
		int minZ = centerTileZ - half;
		for (int z = minZ; z < minZ + (int)brushSize; z++)
		{
			for (int x = minX; x < minX + (int)brushSize; x++)
			{
				if (x >= 0 && x < gridSize && z >= 0 && z < gridSize)
					m_brushTiles.insert(z * gridSize + x);
			}
		}
	}


	std::vector<Vertex> lines;
	DWORD color = D3DCOLOR_ARGB(255, 255, 255, 255);

	if (m_bBrushIsCircle)
	{
		int segments = 64;
		float radius = brushSize / 2.0f * tileSize;

		for (int i = 0; i < segments; i++)
		{
			float a0 = (float)i / segments * XM_2PI;
			float a1 = (float)(i + 1) / segments * XM_2PI;

			float x0 = m_nBrushHitX + cosf(a0) * radius;
			float z0 = m_nBrushHitZ + sinf(a0) * radius;
			float x1 = m_nBrushHitX + cosf(a1) * radius;
			float z1 = m_nBrushHitZ + sinf(a1) * radius;

			float y0 = GetHeightmapPoint(x0, z0) + 1.0f;
			float y1 = GetHeightmapPoint(x1, z1) + 1.0f;

			lines.push_back({ x0, y0, z0, color, 0, 0 });
			lines.push_back({ x1, y1, z1, color, 0, 0 });
		}
	}
	else
	{
		int minX = centerTileX - half;
		int minZ = centerTileZ - half;
		int maxX = minX + (int)brushSize;
		int maxZ = minZ + (int)brushSize;

		if ((m_nBrushMode == HBM_Passmap || m_nBrushMode == HBM_PassmapDesign) && brushSize < 1.0f)
		{
			int passSize = map.GetPassMapSize();
			float passSpacing = (float)(mapSize * MAP_BASESCALE) / (float)passSize;
			int passCenterX = (int)(m_nBrushHitX / passSpacing);
			int passCenterZ = (int)(m_nBrushHitZ / passSpacing);

			float x0w = passCenterX * passSpacing;
			float z0w = passCenterZ * passSpacing;
			float x1w = (passCenterX + 1) * passSpacing;
			float z1w = (passCenterZ + 1) * passSpacing;

			lines.push_back({ x0w, GetHeightmapPoint(x0w, z0w) + 1.0f, z0w, color, 0, 0 });
			lines.push_back({ x1w, GetHeightmapPoint(x1w, z0w) + 1.0f, z0w, color, 0, 0 });
			lines.push_back({ x0w, GetHeightmapPoint(x0w, z1w) + 1.0f, z1w, color, 0, 0 });
			lines.push_back({ x1w, GetHeightmapPoint(x1w, z1w) + 1.0f, z1w, color, 0, 0 });
			lines.push_back({ x0w, GetHeightmapPoint(x0w, z0w) + 1.0f, z0w, color, 0, 0 });
			lines.push_back({ x0w, GetHeightmapPoint(x0w, z1w) + 1.0f, z1w, color, 0, 0 });
			lines.push_back({ x1w, GetHeightmapPoint(x1w, z0w) + 1.0f, z0w, color, 0, 0 });
			lines.push_back({ x1w, GetHeightmapPoint(x1w, z1w) + 1.0f, z1w, color, 0, 0 });
		}
		else
		{
			for (int x = minX; x < maxX; x++)
			{
				float x0 = x * tileSize;
				float x1 = (x + 1) * tileSize;

				float zt = minZ * tileSize;
				lines.push_back({ x0, GetHeightmapPoint(x0, zt) + 1.0f, zt, color, 0, 0 });
				lines.push_back({ x1, GetHeightmapPoint(x1, zt) + 1.0f, zt, color, 0, 0 });

				float zb = maxZ * tileSize;
				lines.push_back({ x0, GetHeightmapPoint(x0, zb) + 1.0f, zb, color, 0, 0 });
				lines.push_back({ x1, GetHeightmapPoint(x1, zb) + 1.0f, zb, color, 0, 0 });
			}

			for (int z = minZ; z < maxZ; z++)
			{
				float z0 = z * tileSize;
				float z1 = (z + 1) * tileSize;

				float xl = minX * tileSize;
				lines.push_back({ xl, GetHeightmapPoint(xl, z0) + 1.0f, z0, color, 0, 0 });
				lines.push_back({ xl, GetHeightmapPoint(xl, z1) + 1.0f, z1, color, 0, 0 });

				float xr = maxX * tileSize;
				lines.push_back({ xr, GetHeightmapPoint(xr, z0) + 1.0f, z0, color, 0, 0 });
				lines.push_back({ xr, GetHeightmapPoint(xr, z1) + 1.0f, z1, color, 0, 0 });
			}
		}
	}

	if (lines.empty())
		return;

	XMMATRIX identity = XMMatrixIdentity();
	XMFLOAT4X4 worldF;
	XMStoreFloat4x4(&worldF, identity);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);
	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_device->SetRenderState(D3DRS_ZENABLE, TRUE);
	m_device->SetFVF(D3DFVF_VERT);
	m_device->DrawPrimitiveUP(D3DPT_LINELIST, (UINT)lines.size() / 2, lines.data(), sizeof(Vertex));

	if (m_nBrushMode == HBM_Texture)
		ProcessMouseClick_Texture();
	else
		ProcessMouseClick_Mapping((m_nBrushMode == HBM_Passmap || m_nBrushMode == HBM_PassmapDesign) ? true : false);
}

void eMapViewer::ProcessMouseClick_Mapping(bool passmap)
{
	if (!ImGui::IsMouseDown(0))
		return;

	if (!m_bBrushHit)
		return;

	int mapSize;
	int gridSize = map.GetGridSize();
	float tileSize = (float)map.GetMapSize() / (float)gridSize * MAP_BASESCALE;
	float pointSpacing;

	if (passmap)
	{
		mapSize = map.GetPassMapSize();
		pointSpacing = (float)(map.GetMapSize() * MAP_BASESCALE) / (float)mapSize;
	}
	else
	{
		mapSize = map.GetMapSize();
		pointSpacing = MAP_BASESCALE;
	}

	float worldRadius = m_fBrushSize / 2.0f * tileSize;
	float pointRadiusFloat = worldRadius / pointSpacing;
	int pointRadius = (int)pointRadiusFloat + 1;

	float fCenterX = m_nBrushHitX / pointSpacing;
	float fCenterZ = m_nBrushHitZ / pointSpacing;
	int centerX = (int)fCenterX;
	int centerZ = (int)fCenterZ;

	unsigned char passValue = m_nPassWeightIndex;


	if (passmap && !m_bBrushIsCircle && m_fBrushSize < 1.0f)
	{
		int passSize = map.GetPassMapSize();
		float passSpacing = (float)(map.GetMapSize() * MAP_BASESCALE) / (float)passSize;
		int nearX = (int)(m_nBrushHitX / passSpacing);
		int nearZ = (int)(m_nBrushHitZ / passSpacing);
		if (nearX >= 0 && nearX < passSize && nearZ >= 0 && nearZ < passSize)
		{
			int ID = nearZ * passSize + nearX;
			if (m_nBrushMode == HBM_PassmapDesign)
				map.SetPassmapDesignValue(ID, passValue);
			else
				map.SetPassmapValue(ID, passValue);
		}
		GeneratePassMapMesh(false);
		GeneratePassMapMesh(true);
		return;
	}

	if (m_bBrushIsCircle)
	{
		if (pointRadiusFloat < 1.0f)
		{
			int nearX = (int)roundf(fCenterX);
			int nearZ = (int)roundf(fCenterZ);
			if (nearX >= 0 && nearX < mapSize && nearZ >= 0 && nearZ < mapSize)
			{
				int ID = nearZ * mapSize + nearX;
				if (passmap)
				{
					if (m_nBrushMode == HBM_PassmapDesign)
						map.SetPassmapDesignValue(ID, passValue);
					else
						map.SetPassmapValue(ID, passValue);
				}
				else
				{
					float h = map.GetHeightMapPoint(ID);
					PerformHeightmapOperation(ID, h);
				}
			}
		}
		else
		{
			for (int z = centerZ - pointRadius; z <= centerZ + pointRadius; z++)
			{
				for (int x = centerX - pointRadius; x <= centerX + pointRadius; x++)
				{
					if (x < 0 || x >= mapSize || z < 0 || z >= mapSize)
						continue;
					float dx = (float)x - fCenterX;
					float dz = (float)z - fCenterZ;
					if (dx * dx + dz * dz > pointRadiusFloat * pointRadiusFloat)
						continue;
					int ID = z * mapSize + x;
					if (passmap)
					{
						if (m_nBrushMode == HBM_PassmapDesign)
							map.SetPassmapDesignValue(ID, passValue);
						else
							map.SetPassmapValue(ID, passValue);
					}
					else
					{
						float h = map.GetHeightMapPoint(ID);
						PerformHeightmapOperation(ID, h);
					}
				}
			}
		}
	}
	else
	{
		int pointsPerTile = passmap ? (map.GetPassMapSize() / gridSize) : (map.GetMapSize() / gridSize);
		int tileCenterX = (int)(m_nBrushHitX / tileSize);
		int tileCenterZ = (int)(m_nBrushHitZ / tileSize);
		int tileCount = (int)m_fBrushSize;

		if (tileCount < 1) 
			tileCount = 1;

		int tileHalf = tileCount / 2;
		int minTileX = tileCenterX - tileHalf;
		int minTileZ = tileCenterZ - tileHalf;

		for (int tz = minTileZ; tz < minTileZ + tileCount; tz++)
		{
			for (int tx = minTileX; tx < minTileX + tileCount; tx++)
			{
				int x0 = tx * pointsPerTile;
				int z0 = tz * pointsPerTile;
				int x1 = (tx + 1) * pointsPerTile;
				int z1 = (tz + 1) * pointsPerTile;

				for (int z = z0; z < z1; z++)
				{
					for (int x = x0; x < x1; x++)
					{
						if (x < 0 || x >= mapSize || z < 0 || z >= mapSize)
							continue;
						int ID = z * mapSize + x;
						if (passmap)
						{
							if (m_nBrushMode == HBM_PassmapDesign)
								map.SetPassmapDesignValue(ID, passValue);
							else
								map.SetPassmapValue(ID, passValue);
						}
						else
						{
							float h = map.GetHeightMapPoint(ID);
							PerformHeightmapOperation(ID, h);
						}
					}
				}
			}
		}

		centerX = minTileX * pointsPerTile;
		centerZ = minTileZ * pointsPerTile;
		pointRadius = tileCount * pointsPerTile;
	}

	if (passmap)
	{
		GeneratePassMapMesh(false);
		GeneratePassMapMesh(true);
	}
	else
	{
		int pointsPerTile = map.GetMapSize() / map.GetGridSize();
		RefreshHeightmapRegion(centerX - pointRadius - pointsPerTile, centerZ - pointRadius - pointsPerTile,
			centerX + pointRadius + pointsPerTile, centerZ + pointRadius + pointsPerTile);
	}
	GenerateTileGridMesh();
}

void eMapViewer::ProcessMouseClick_Texture()
{
	if (!ImGui::IsMouseDown(0))
		return;
	if (!m_bBrushHit)
		return;

	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float tileSize = (float)mapSize / (float)gridSize * MAP_BASESCALE;
	TileMapInfo& tiles = map.GetTiles();

	int centerTileX = (int)(m_nBrushHitX / tileSize);
	int centerTileZ = (int)(m_nBrushHitZ / tileSize);

	if (centerTileX < 0 || centerTileX >= gridSize || centerTileZ < 0 || centerTileZ >= gridSize)
		return;

	std::set<int> affectedTiles;

	if (m_fBrushSize <= 1.0f && !m_bBrushIsCircle)
	{
		affectedTiles.insert(centerTileZ * gridSize + centerTileX);
	}
	else if (m_bBrushIsCircle)
	{
		float radius = m_fBrushSize / 2.0f;
		int half = (int)ceilf(radius);

		for (int z = centerTileZ - half; z <= centerTileZ + half; z++)
		{
			for (int x = centerTileX - half; x <= centerTileX + half; x++)
			{
				if (x < 0 || x >= gridSize || z < 0 || z >= gridSize)
					continue;

				float dx = (float)(x - centerTileX);
				float dz = (float)(z - centerTileZ);

				if (dx * dx + dz * dz > radius * radius)
					continue;

				affectedTiles.insert(z * gridSize + x);
			}
		}


		if (affectedTiles.empty())
			affectedTiles.insert(centerTileZ * gridSize + centerTileX);
	}
	else
	{
		int half = (int)m_fBrushSize / 2;
		int size = (int)m_fBrushSize;
		if (size < 1) size = 1;
		int minX = centerTileX - half;
		int minZ = centerTileZ - half;

		for (int z = minZ; z < minZ + size; z++)
		{
			for (int x = minX; x < minX + size; x++)
			{
				if (x >= 0 && x < gridSize && z >= 0 && z < gridSize)
					affectedTiles.insert(z * gridSize + x);
			}
		}
	}
	for (int tileID : affectedTiles)
	{
		tiles.tiles[tileID].tileName = m_strSelectedTileTexture;
	}

	RefreshMap();
}

void eMapViewer::OpenMap()
{
	std::wstring file = SetPathFromButton(L"SSL Map (*.ssl)\0*.ssl\0All Files (*.*)\0*.*\0", L"ssl", m_hWnd);

	if (file.empty())
		return;

	if (map.Load(file))
	{
		OnMapLoaded();
	}
}

void eMapViewer::SaveMapToImage(ImageExportMode exportMode)
{
	SwitchToWorkingFolder();

	int mapSize = map.GetMapSize();

	float minH = map.GetMinHeight();
	float maxH = map.GetMaxHeight();
	float range = maxH - minH;
	if (range < 0.001f)
		range = 1.0f;

	std::string output = map.GetCleanMapName();

	switch (exportMode)
	{
	case IEM_Heightmap:
		output += "_heightmap.png";
		break;
	case IEM_Colormap:
		output += "_colormap.bmp";
		break;
	case IEM_Passmap:
		output += "_passmap.bmp";
		break;
	case IEM_PassmapDesign:
		output += "_passmap_design.bmp";
		break;
	default:
		break;
	}


	if (exportMode == IEM_Heightmap)
	{
		std::vector<unsigned short> pixels(mapSize * mapSize);
		for (int i = 0; i < mapSize * mapSize; i++)
		{
			float point = map.GetHeightMapPoint(i);
			float normalized = (point - minH) / range;
			unsigned short color = (normalized * 65535.0);
			pixels[i] = color;
			changeEndSHORT((short*)&pixels[i]);
		}
		lodepng::encode(output, reinterpret_cast<unsigned char*>(pixels.data()),
			mapSize, mapSize, LCT_GREY, 16);
	}
	else
	{
		std::vector<rgb_pal_entry> palImage;

		int imageSize = mapSize;

		if (exportMode == IEM_Passmap || exportMode == IEM_PassmapDesign)
			imageSize = map.GetPassMapSize();

		int len = imageSize * imageSize;


		for (int i = 0; i < len; i++)
		{
			rgb_pal_entry color;

			char* pixels = map.GetColorMapPixels();

			switch (exportMode)
			{
			case IEM_Passmap:
				pixels = map.GetPassMapData();
				break;
			case IEM_PassmapDesign:
				pixels = map.GetPassMapDesignData();
				break;
			default:
				break;
			}

			if (exportMode == IEM_Colormap)
			{
				color.r = 255 - pixels[i * 4 + 2];
				color.g = 255 - pixels[i * 4 + 1];
				color.b = 255 - pixels[i * 4 + 0];
			}
			else
			{
				unsigned char val = (unsigned char)pixels[i];;
				color.r = val;
				color.g = val;
				color.b = val;
			}

			palImage.push_back(color);
		}


		// create bmp
		bmp_header bmp;
		bmp_info_header bmpf;
		bmp.bfType = 'MB';
		bmp.bfSize = (palImage.size() * sizeof(rgb_pal_entry)) + sizeof(bmp_header) + sizeof(bmp_info_header);
		bmp.bfReserved1 = 0;
		bmp.bfReserved2 = 0;
		bmp.bfOffBits = sizeof(bmp_header) + sizeof(bmp_info_header);
		bmpf.biSize = sizeof(bmp_info_header);
		bmpf.biWidth = imageSize;
		bmpf.biHeight = imageSize;
		bmpf.biPlanes = 1;
		bmpf.biBitCount = 24;
		bmpf.biSizeImage = imageSize * imageSize * sizeof(rgb_pal_entry);
		bmpf.biCompression = 0;
		bmpf.biXPelsPerMeter = 2880;
		bmpf.biYPelsPerMeter = 2880;
		bmpf.biClrUsed = 0;
		bmpf.biClrImportant = 0;

		std::ofstream oFile(output, std::ofstream::binary);
		oFile.write((char*)&bmp, sizeof(bmp_header));
		oFile.write((char*)&bmpf, sizeof(bmp_info_header));


		for (int y = imageSize - 1; y >= 0; y--)
		{
			for (int x = 0; x < imageSize; x++)
			{
				oFile.write((char*)&palImage[x + (y * imageSize)], sizeof(rgb_pal_entry));
			}
		}

	}

	
	InfoBox("Image saved as %s", output.c_str());
}

void eMapViewer::LoadImageToMap(ImageExportMode importMode)
{
	std::wstring file = SetPathFromButton(L"24 bit Bitmap (*.bmp)\0*.bmp\0All Files (*.*)\0*.*\0", L"bmp", m_hWnd);

	if (file.empty())
		return;

	int expectedSize = map.GetMapSize();

	switch (importMode)
	{
	case IEM_Passmap:
	case IEM_PassmapDesign:
		expectedSize = map.GetPassMapSize();
		break;
	default:
		break;
	}

	std::ifstream pFile(file, std::ifstream::binary);

	if (!pFile)
	{
		ErrorBox("Error opening file: %ws", file.c_str());
		return;
	}

	bmp_header bmp;
	bmp_info_header bmpf;

	pFile.read((char*)&bmp, sizeof(bmp_header));
	pFile.read((char*)&bmpf, sizeof(bmp_info_header));

	if (!(bmp.bfType == 'MB'))
	{
		ErrorBox("BMP Error: %s", "Not a valid BMP file!");
		return;
	}

	if (!(bmpf.biBitCount == 24 && bmpf.biCompression == 0))
	{
		ErrorBox("BMP Error: %ws is not a valid 24 bit BMP image!", file.c_str());
		return;
	}

	int w = bmpf.biWidth;
	int h = bmpf.biHeight;

	if (!(w == expectedSize && h == expectedSize))
	{
		ErrorBox("BMP dimensions aren't equal to the required size, expected %dx%d, got %dx%d.", expectedSize, expectedSize, w, h);
		return;
	}

	pFile.seekg(sizeof(bmp_header) + sizeof(bmp_info_header), pFile.beg);
	auto dataSize = (w * h) * sizeof(rgb_pal_entry);
	auto dataBuff = std::make_unique<char[]>(dataSize);
	pFile.read(dataBuff.get(), dataSize);

	int pixelLen = 4;
	char* dest = map.GetColorMapPixels();
	if (importMode == IEM_Passmap || importMode == IEM_PassmapDesign)
	{
		pixelLen = 1;
		dest = map.GetPassMapData();
		if (importMode == IEM_PassmapDesign)
			dest = map.GetPassMapDesignData();
	}


	for (int y = expectedSize - 1; y >= 0; y--)
	{
		for (int x = 0; x < expectedSize; x++)
		{
			int srcIdx = (x + y * expectedSize) * 3; 
			unsigned char b = dataBuff[srcIdx + 0];
			unsigned char g = dataBuff[srcIdx + 1];
			unsigned char r = dataBuff[srcIdx + 2];

			if (importMode == IEM_Passmap || importMode == IEM_PassmapDesign)
			{
				int dstIdx = x + (expectedSize - 1 - y) * expectedSize;
				dest[dstIdx] = (char)(r);
			}
			else
			{
				int dstIdx = (x + (expectedSize - 1 - y) * expectedSize) * 4;
				dest[dstIdx + 0] = 255 - r;
				dest[dstIdx + 1] = 255 - g;
				dest[dstIdx + 2] = 255 - b;
				dest[dstIdx + 3] = (char)255;
			}
		}
	}

	switch (importMode)
	{
	case IEM_Colormap:
		InfoBox("Parsed new color map succesfully. Generating new map...");
		CreateColorMap();
		break;
	case IEM_Passmap:
		InfoBox("Parsed new passmap succesfully. Generating new map...");
		GeneratePassMapMesh(false);
		break;
	case IEM_PassmapDesign:
		InfoBox("Parsed new passmap design succesfully. Generating new map...");
		GeneratePassMapMesh(true);
		break;
	default:
		break;
	}


}

void eMapViewer::TakeMapSnapshot()
{
	std::wstring file = SetSavePathFromButton(L"Map Snapshot (*.bmp)\0*.bmp\0All Files (*.*)\0*.*\0", L"bmp", m_hWnd);

	if (file.empty())
		return;

	int mapSize = map.GetMapSize();
	int renderSize = mapSize;

	switch (m_nSnapshotMode)
	{
	case SM_Passmap:
		renderSize = map.GetPassMapSize();
		break;
	case SM_Default:
		renderSize = mapSize;
		break;
	case SM_Minimap:
		renderSize = 1024;
		break;
	case SM_MinimapPlus:
		renderSize = 2048;
		break;
	default:
		break;
	}

	float gameScale = MAP_BASESCALE;
	float worldSize = mapSize * gameScale;
	viewer.SwitchToWorkingFolder();

	IDirect3DTexture9* renderTex = nullptr;
	IDirect3DSurface9* renderSurf = nullptr;
	IDirect3DSurface9* oldBuffer = nullptr;
	IDirect3DSurface9* oldDepth = nullptr;


	m_device->CreateTexture(renderSize, renderSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &renderTex, nullptr);
	renderTex->GetSurfaceLevel(0, &renderSurf);
	m_device->GetRenderTarget(0, &oldBuffer);
	m_device->GetDepthStencilSurface(&oldDepth);

	IDirect3DSurface9* depthSurf = nullptr;
	m_device->CreateDepthStencilSurface(renderSize, renderSize, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &depthSurf, nullptr);
	m_device->SetDepthStencilSurface(depthSurf);


	m_device->SetRenderTarget(0, renderSurf);
	m_device->SetDepthStencilSurface(depthSurf);
	m_device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF000000, 1.0f, 0);


	D3DXMATRIX proj, view;
	D3DXMatrixOrthoLH(&proj, worldSize, worldSize, 1.0f, 50000.0f);

	D3DXVECTOR3 eye(worldSize * 0.5f, 10000.0f, worldSize * 0.5f);
	D3DXVECTOR3 at(worldSize * 0.5f, 0.0f, worldSize * 0.5f);
	D3DXVECTOR3 up(0.0f, 0.0f, 1.0f);
	D3DXMatrixLookAtLH(&view, &eye, &at, &up);

	m_device->SetTransform(D3DTS_PROJECTION, &proj);
	m_device->SetTransform(D3DTS_VIEW, &view);
	D3DXMATRIX world;
	D3DXMatrixIdentity(&world);
	m_device->SetTransform(D3DTS_WORLD, &world);

	m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);


	RenderMap();

	IDirect3DSurface9* sysMemSurf = nullptr;
	m_device->CreateOffscreenPlainSurface(renderSize, renderSize,D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sysMemSurf, nullptr);
	m_device->GetRenderTargetData(renderSurf, sysMemSurf);

	D3DLOCKED_RECT locked;
	sysMemSurf->LockRect(&locked, nullptr, D3DLOCK_READONLY);

	std::ofstream  oFile(file, std::ofstream::binary);
	bmp_header bmp = {};
	bmp_info_header info = {};
	bmp.bfType = 'MB';
	bmp.bfSize = sizeof(bmp_header) + sizeof(bmp_info_header) + renderSize * renderSize * sizeof(rgb_pal_entry);
	bmp.bfOffBits = sizeof(bmp_header) + sizeof(bmp_info_header);
	info.biSize = sizeof(bmp_info_header);
	info.biWidth = renderSize;
	info.biHeight = renderSize;
	info.biPlanes = 1;
	info.biBitCount = 24;
	info.biCompression = 0;
	oFile.write((char*)&bmp, sizeof(bmp));
	oFile.write((char*)&info, sizeof(info));

	if (m_nSnapshotMode == SM_Minimap || m_nSnapshotMode == SM_MinimapPlus)
	{
		for (int y = 0; y < renderSize; y++)
		{
			unsigned char* row = (unsigned char*)locked.pBits + y * locked.Pitch;
			for (int x = 0; x < renderSize; x++)
			{

				unsigned char r = row[x * 4 + 0];
				unsigned char g = row[x * 4 + 1];
				unsigned char b = row[x * 4 + 2];
				oFile.write((char*)&r, sizeof(char));
				oFile.write((char*)&g, sizeof(char));
				oFile.write((char*)&b, sizeof(char));
			}
		}
	}
	else
	{
		for (int y = renderSize - 1; y >= 0; y--)
		{
			unsigned char* row = (unsigned char*)locked.pBits + y * locked.Pitch;
			for (int x = 0; x < renderSize; x++)
			{

				unsigned char r = row[x * 4 + 0];
				unsigned char g = row[x * 4 + 1];
				unsigned char b = row[x * 4 + 2];
				oFile.write((char*)&r, sizeof(char));
				oFile.write((char*)&g, sizeof(char));
				oFile.write((char*)&b, sizeof(char));
			}
		}
	}


	sysMemSurf->UnlockRect();
	oFile.close();


	m_device->SetRenderTarget(0, oldBuffer);
	m_device->SetDepthStencilSurface(oldDepth);
	sysMemSurf->Release();
	renderSurf->Release();
	renderTex->Release();
	oldBuffer->Release();
	oldDepth->Release();
	depthSurf->Release();
	InfoBox("Snapshot done.");
}


void eMapViewer::GenerateHeightMapMesh()
{
	DestroyHeightMapMesh();
	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSize = (float)mapSize / (float)gridSize;

	std::map<std::wstring, std::vector<int>> texGroups;
	TileMapInfo& tiles = map.GetTiles();

	for (int i = 0; i < gridSize * gridSize; i++)
		texGroups[tiles.tiles[i].tileName].push_back(i);

	m_heightMapMesh.resize(texGroups.size());
	int meshID = 0;

	for (auto& group : texGroups)
	{
		int totalVerts = 0;
		for (int cellID : group.second)
		{
			int tileX = cellID % gridSize;
			int tileZ = cellID / gridSize;
			int x0 = (int)(tileX * cellSize);
			int z0 = (int)(tileZ * cellSize);
			int x1 = (int)((tileX + 1) * cellSize);
			int z1 = (int)((tileZ + 1) * cellSize);
			if (x1 >= mapSize) x1 = mapSize - 1;
			if (z1 >= mapSize) z1 = mapSize - 1;
			totalVerts += (x1 - x0) * (z1 - z0) * 6;
		}

		TileMesh& tm = m_heightMapMesh[meshID];
		tm.texName = group.first;
		m_device->CreateVertexBuffer(totalVerts * sizeof(MapVertex), 0, D3DFVF_MAPVERT, D3DPOOL_MANAGED, &tm.verts, nullptr);

		MapVertex* v;
		tm.verts->Lock(0, 0, (void**)&v, 0);
		int numVert = 0;

		for (int cellID : group.second) 
		{
			int tileX = cellID % gridSize;
			int tileZ = cellID / gridSize;
			TileInfo& cell = tiles.tiles[cellID];

			int x0 = (int)(tileX * cellSize);
			int z0 = (int)(tileZ * cellSize);
			int x1 = (int)((tileX + 1) * cellSize);
			int z1 = (int)((tileZ + 1) * cellSize);

			if (x1 >= mapSize) x1 = mapSize - 1;
			if (z1 >= mapSize) z1 = mapSize - 1;

			int cellW = x1 - x0;
			int cellH = z1 - z0;

			if (cellW <= 0 || cellH <= 0) 
				continue;

			for (int z = z0; z < z1; z++) 
			{
				for (int x = x0; x < x1; x++)
				{
					int verts[4][2] = { {x,z}, {x + 1,z}, {x,z + 1}, {x + 1,z + 1} };
					static int face[6] = { 0,1,2, 2,1,3 };
					for (int f = 0; f < 6; f++) 
					{
						int cx = verts[face[f]][0];
						int cz = verts[face[f]][1];

						if (cx >= mapSize) 
							cx = mapSize - 1;

						if (cz >= mapSize)
							cz = mapSize - 1;

						float h = map.GetHeightMapPoint(cz * mapSize + cx);
						float lu = (float)(cx - x0) / (float)cellW;
						float lv = (float)(cz - z0) / (float)cellH;
						float ru = 1.0 * lu - 1.0 * lv + 0.5f;
						float rv = 1.0 * lu + 1.0 * lv - 0.5f;
						float cu = (float)cx / (float)(mapSize - 1);
						float cv = (float)cz / (float)(mapSize - 1);
						float lightLevel = CalculateLight(cx, cz, mapSize);
						int lightColor = static_cast<int>(lightLevel * 255.0f);
						v[numVert].x = cx * gameScale;
						v[numVert].y = h;
						v[numVert].z = cz * gameScale;
						v[numVert].diffuse = D3DCOLOR_XRGB(lightColor, lightColor, lightColor);
						v[numVert].u = ru;
						v[numVert].v = rv;
						v[numVert].colorU = cu;
						v[numVert].colorV = cv;
						numVert++;
					}
				}
			}
		}

		tm.numVerts = numVert;
		tm.verts->Unlock();
		tm.cellIDs = group.second;
		meshID++;
	}
	//LoadTileTextures();
}

void eMapViewer::DestroyHeightMapMesh()
{
	for (unsigned int i = 0; i < m_heightMapMesh.size(); i++)
	{
		TileMesh& tm = m_heightMapMesh[i];
		tm.verts->Release();
		tm.verts = nullptr;
		tm.numVerts = 0;
	}

	//UnloadTileTextures();
}

void eMapViewer::RefreshHeightmapRegion(int editMinX, int editMinZ, int editMaxX, int editMaxZ)
{
	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSize = (float)mapSize / (float)gridSize;
	TileMapInfo& tiles = map.GetTiles();

	for (auto& tm : m_heightMapMesh)
	{
		MapVertex* v;
		tm.verts->Lock(0, 0, (void**)&v, 0);

		int vertIdx = 0;

		std::vector<int> cellIDs;
		for (int i = 0; i < gridSize * gridSize; i++)
		{
			if (tiles.tiles[i].tileName == tm.texName)
				cellIDs.push_back(i);
		}

		for (int cellID : cellIDs)
		{
			int tileX = cellID % gridSize;
			int tileZ = cellID / gridSize;
			int x0 = (int)(tileX * cellSize);
			int z0 = (int)(tileZ * cellSize);
			int x1 = (int)((tileX + 1) * cellSize);
			int z1 = (int)((tileZ + 1) * cellSize);
			if (x1 >= mapSize) x1 = mapSize - 1;
			if (z1 >= mapSize) z1 = mapSize - 1;
			int cellW = x1 - x0;
			int cellH = z1 - z0;
			if (cellW <= 0 || cellH <= 0) continue;

			bool needsUpdate = !(x1 < editMinX || x0 > editMaxX || z1 < editMinZ || z0 > editMaxZ);

			for (int z = z0; z < z1; z++)
			{
				for (int x = x0; x < x1; x++)
				{
					int verts[4][2] = { {x,z}, {x + 1,z}, {x,z + 1}, {x + 1,z + 1} };
					static int face[6] = { 0,1,2, 2,1,3 };

					if (needsUpdate)
					{
						for (int f = 0; f < 6; f++)
						{
							int cx = verts[face[f]][0];
							int cz = verts[face[f]][1];
							if (cx >= mapSize) cx = mapSize - 1;
							if (cz >= mapSize) cz = mapSize - 1;
							float h = map.GetHeightMapPoint(cz * mapSize + cx);
							float lightLevel = CalculateLight(cx, cz, mapSize);
							int lightColor = (int)(lightLevel * 255.0f);
							v[vertIdx].y = h;
							v[vertIdx].diffuse = D3DCOLOR_XRGB(lightColor, lightColor, lightColor);
							vertIdx++;
						}
					}
					else
					{
						// 3 faces
						vertIdx += 6;
					}
				}
			}
		}

		tm.verts->Unlock();
	}
}


void eMapViewer::LoadTileTextures()
{
	TileMapInfo& tiles = map.GetTiles();
	viewer.SwitchToWorkingFolder();
	std::filesystem::current_path(tiles.tilePath);


	WIN32_FIND_DATA ffd;
	HANDLE hFind = INVALID_HANDLE_VALUE;

	// todo: filesystem
	hFind = FindFirstFile(L"*.dds", &ffd);

	if (INVALID_HANDLE_VALUE == hFind)
	{
		ErrorBox("FindFirstFile %d", GetLastError());
		return;
	}

	do
	{
		std::wstring tileName = ffd.cFileName;

		if (m_tileTextures.count(tileName))
			continue;

		IDirect3DTexture9* tex = nullptr;

		LoadTileTexture(tileName.c_str(), &tex);

		m_tileTextures[tileName] = tex;
	} while (FindNextFile(hFind, &ffd) != 0);

	FindClose(hFind);

	viewer.SwitchToWorkingFolder();
}

void eMapViewer::LoadTileTexture(std::wstring path, IDirect3DTexture9** tex)
{
	D3DXCreateTextureFromFileEx(m_device, path.c_str(), D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_FILTER_LINEAR, D3DX_FILTER_LINEAR,
		0, nullptr, nullptr, tex);
	// imgui display workaround for alpha dxt5
	if (tex)
	{
		D3DLOCKED_RECT lr;
		if (SUCCEEDED((*tex)->LockRect(0, &lr, nullptr, 0)))
		{
			D3DSURFACE_DESC desc;
			(*tex)->GetLevelDesc(0, &desc);
			for (UINT y = 0; y < desc.Height; y++)
			{
				DWORD* row = (DWORD*)((BYTE*)lr.pBits + y * lr.Pitch);
				for (UINT x = 0; x < desc.Width; x++)
					row[x] |= 0xFF000000;
			}
			(*tex)->UnlockRect(0);
		}
	}
}

void eMapViewer::LoadShaderTextures()
{
	TileMapInfo& tiles = map.GetTiles();
	viewer.SwitchToWorkingFolder();

	std::vector<std::wstring> files;

	for (auto& file : std::filesystem::directory_iterator(tiles.tilePath))
	{
		if (!file.is_directory())
		{
			std::wstring filePath = file.path().wstring();

			std::wstring extension = filePath.substr(filePath.find_last_of(L".") + 1);
			std::transform(extension.begin(), extension.end(), extension.begin(), tolower);

			if (extension == L"shader")
				files.push_back(file.path().wstring());
		}

	}
	viewer.SwitchToWorkingFolder();
	for (auto& shaderPath : files)
	{
		IDirect3DTexture9* tex = nullptr;
		LoadShader(shaderPath, &tex);

		std::wstring shaderName = shaderPath.substr(shaderPath.find_last_of(L"\\") + 1);
		m_tileTextures[shaderName] = tex;
	}
}

void eMapViewer::LoadShader(std::wstring path, IDirect3DTexture9** tex)
{
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(path.c_str());

	for (pugi::xml_node section : doc.child(L"Ini").children(L"Section"))
	{
		std::wstring name = section.attribute(L"name").as_string();
		std::wstring path;
		if (name == L"MAPS")
		{
			path = section.find_child_by_attribute(L"Key", L"name", L"FRAME").child_value();
			std::replace(path.begin(), path.end(), '%', '0');

			if (!path.empty())
				LoadTileTexture(path.c_str(), &(*tex));
		}


	}
}

void eMapViewer::UnloadTileTextures()
{
	for (auto& tex : m_tileTextures)
	{
		if (tex.second) 
			tex.second->Release();
	}
	m_tileTextures.clear();
}

void eMapViewer::CreateSphereMask()
{
	if (!m_pCircleMask)
	{
		m_device->CreateTexture(m_nFakeBlendingTexSize, m_nFakeBlendingTexSize, 1, 0, D3DFMT_A8R8G8B8,
			D3DPOOL_MANAGED, &m_pCircleMask, nullptr);

		D3DLOCKED_RECT lr;
		m_pCircleMask->LockRect(0, &lr, nullptr, 0);
		for (int y = 0; y < m_nFakeBlendingTexSize; y++)
		{
			DWORD* row = (DWORD*)((BYTE*)lr.pBits + y * lr.Pitch);
			for (int x = 0; x < m_nFakeBlendingTexSize; x++)
			{
				float u = (float)x / (m_nFakeBlendingTexSize - 1) * 2.0f - 1.0f;
				float v = (float)y / (m_nFakeBlendingTexSize - 1) * 2.0f - 1.0f;
				float dist = sqrtf(u * u + v * v);
				float alpha = 1.0f - min(max(dist, 0.0f), 1.0f);
				alpha = powf(alpha, 0.55f);
				alpha = alpha * alpha * (3.0f - 2.0f * alpha);
				BYTE a = (BYTE)(alpha * 255.0f);
				row[x] = (a << 24) | 0x00FFFFFF;
			}
		}
		m_pCircleMask->UnlockRect(0);
	}
}

void eMapViewer::LoadHeightmap(float min, float max)
{
	std::wstring file = SetPathFromButton(L"16 bit GrayscalePNG Image (*.png)\0*.png\0All Files (*.*)\0*.*\0", L"png", m_hWnd);

	if (file.empty())
		return;

	int mapSize = map.GetMapSize();

	std::vector<unsigned char> raw;
	unsigned int w;
	unsigned int h;

	std::string fileA(file.begin(), file.end());
	int result = lodepng::decode(raw, w, h, fileA.c_str(), LCT_GREY, 16);

	if (result)
	{
		ErrorBox("PNG Error: %s", lodepng_error_text(result));
		return;
	}

	if (!(w == mapSize && h == mapSize))
	{
		ErrorBox("PNG dimensions aren't equal to the map size, expected %dx%d, got %dx%d.", mapSize, mapSize, w, h);
	}

	unsigned short maxVal = 0;
	for (unsigned i = 0; i < w * h; i++) {
		unsigned short val = (raw[i * 2] << 8) | raw[i * 2 + 1];
		float normal = static_cast<float>(val) / 65535.0f;
		float value = min + normal * (max - min);
		map.SetHeightMapPoint(i, value);
	}

	InfoBox("Parsed new height map succesfully. Generating new map...");
	RefreshMap();
}

void eMapViewer::SaveHeightmap()
{
	std::wstring file = SetSavePathFromButton(L"Heightmap Binary (displace) (*.bin)\0*.bin\0All Files (*.*)\0*.*\0", L"bin", m_hWnd);

	if (file.empty())
		return;

	int mapSize = map.GetMapSize();

	std::ofstream displace(file, std::ofstream::binary);
	
	for (int i = 0; i < mapSize * mapSize; i++)
	{
		float point = map.GetHeightMapPoint(i);
		displace.write((char*)&point, sizeof(float));
	}

	displace.close();
	InfoBox("Heightmap saved at %ws", file.c_str());
}

void eMapViewer::PerformHeightmapOperation(int id, float val)
{
	TileMapInfo& tiles = map.GetTiles();
	float delta = GetDeltaTime();
	if (m_nBrushMode == HBM_Raise)
		val += m_fBrushStrength * delta;
	else if (m_nBrushMode == HBM_Lower)
		val -= m_fBrushStrength * delta;
	else if (m_nBrushMode == HBM_Flat)
		val = map.GetMinHeight();

	map.SetHeightMapPoint(id, val);
}

float eMapViewer::GetHeightmapPoint(float worldX, float worldZ)
{
	float gameScale = MAP_BASESCALE;
	int mapSize = map.GetMapSize();

	float hx = worldX / gameScale;
	float hz = worldZ / gameScale;
	int ix = (int)hx;
	int iz = (int)hz;

	if (ix >= 0 && ix < mapSize - 1 && iz >= 0 && iz < mapSize - 1)
	{
		float fx = hx - ix;
		float fz = hz - iz;
		float h00 = map.GetHeightMapPoint(iz * mapSize + ix);
		float h10 = map.GetHeightMapPoint(iz * mapSize + ix + 1);
		float h01 = map.GetHeightMapPoint((iz + 1) * mapSize + ix);
		float h11 = map.GetHeightMapPoint((iz + 1) * mapSize + ix + 1);
		return h00 * (1 - fx) * (1 - fz) + h10 * fx * (1 - fz) + h01 * (1 - fx) * fz + h11 * fx * fz;
	}
	return 0.0f;
}

void eMapViewer::SaveTileGrid()
{
	std::wstring file = SetSavePathFromButton(L"Tile Grid (*.tile)\0*.tile\0All Files (*.*)\0*.*\0", L"tile", m_hWnd);

	if (file.empty())
		return;

	int mapSize = map.GetMapSize();
	TileMapInfo& tilesInfo = map.GetTiles();

	int gridSize = map.GetGridSize();

	std::ofstream tiles(file);
	std::string tilePathStr(tilesInfo.tilePath.begin(), tilesInfo.tilePath.end());
	tiles << tilePathStr << std::endl;
	tiles << gridSize << std::endl;

	for (int i = 0; i < gridSize; i++)
	{
		for (int a = 0; a < gridSize; a++)
		{
			std::wstring tileName = tilesInfo.tiles[i * gridSize + a].tileName;
			std::string tileNameStr(tileName.begin(), tileName.end());
			tiles << tileNameStr << "\t" << 0 << "\t";
		}
		tiles << std::endl;
	}


	InfoBox("Tile grid saved at %ws", file.c_str());
}

void eMapViewer::GenerateTileGridMesh()
{
	DestroyTileGridMesh();
	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSize = (float)mapSize / (float)gridSize;
	float yOffset = 0.05f; 

	int linesPerDir = gridSize + 1;
	int segmentsPerLine = mapSize; 
	int totalVerts = linesPerDir * 2 * segmentsPerLine * 2;

	m_device->CreateVertexBuffer(totalVerts * sizeof(MapVertex), 0, D3DFVF_MAPVERT, D3DPOOL_MANAGED, &m_tileGridMesh, nullptr);
	MapVertex* v;
	m_tileGridMesh->Lock(0, 0, (void**)&v, 0);
	int vertNum = 0;
	DWORD tileColor = D3DCOLOR_ARGB(128, 255, 255, 0);

	for (int i = 0; i <= gridSize; i++) 
	{
		float x = i * cellSize;
		for (int z = 0; z < mapSize; z++)
		{
			int ix = static_cast<int>(x);
			int iz1 = z;
			int iz2 = z + 1;

			if (ix < 0) 
				ix = 0; 

			if (ix >= mapSize) 
				ix = mapSize - 1;

			if (iz1 >= mapSize) 
				iz1 = mapSize - 1;

			if (iz2 >= mapSize) 
				iz2 = mapSize - 1;

			float h1 = map.GetHeightMapPoint(iz1 * mapSize + ix) + yOffset;
			float h2 = map.GetHeightMapPoint(iz2 * mapSize + ix) + yOffset;

			v[vertNum++] = { x * gameScale, h1, z * gameScale, tileColor, 0, 0 };
			v[vertNum++] = { x * gameScale, h2, (z + 1) * gameScale, tileColor, 0, 0 };
		}
	}


	for (int i = 0; i <= gridSize; i++) 
	{
		float z = i * cellSize;
		int iz = static_cast<int>(z);

		if (iz < 0) 
			iz = 0; 
		
		if (iz >= mapSize) 
			iz = mapSize - 1;

		for (int x = 0; x < mapSize; x++) 
		{
			int ix1 = x; 
			int ix2 = x + 1;

			if (ix1 >= mapSize) 
				ix1 = mapSize - 1;

			if (ix2 >= mapSize) 
				ix2 = mapSize - 1;

			float h1 = map.GetHeightMapPoint(iz * mapSize + ix1) + yOffset;
			float h2 = map.GetHeightMapPoint(iz * mapSize + ix2) + yOffset;

			v[vertNum++] = { x * gameScale, h1, z * gameScale, tileColor, 0, 0 };
			v[vertNum++] = { (x + 1) * gameScale, h2, z * gameScale, tileColor, 0, 0 };
		}
	}

	m_tileGridMeshNumVertexes = vertNum;
	m_tileGridMesh->Unlock();
}

void eMapViewer::DestroyTileGridMesh()
{
	if (m_tileGridMesh)
	{
		m_tileGridMesh->Release();
		m_tileGridMesh = nullptr;
		m_tileGridMeshNumVertexes = 0;
	}
}

void eMapViewer::GenerateFakeBlending()
{
	DestroyFakeBlending();
	CreateSphereMask();

	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSizeF = (float)mapSize / (float)gridSize;
	TileMapInfo& tiles = map.GetTiles();

	// store all active tiles
	std::map<std::wstring, std::vector<int>> texGroups;
	for (int i = 0; i < gridSize * gridSize; i++)
		texGroups[tiles.tiles[i].tileName].push_back(i);


	// scan 3x3 area per tile to check for different texture tiles
	for (auto& [texName, cells] : texGroups)
	{
		bool needsBlend = false;
		for (int cellID : cells)
		{
			int cx = cellID % gridSize;
			int cz = cellID / gridSize;
			for (int dz = -1; dz <= 1 && !needsBlend; dz++)
				for (int dx = -1; dx <= 1 && !needsBlend; dx++)
				{
					if (dx == 0 && dz == 0) 
						continue;
					int nx = cx + dx;
					int nz = cz + dz;

					if (nx < 0 || nx >= gridSize || nz < 0 || nz >= gridSize) 
						continue;

					if (tiles.tiles[nz * gridSize + nx].tileName != texName)
						needsBlend = true;
				}
		}
		if (!needsBlend) 
			continue;

		int totalVerts = 0;

		std::vector<MapTileBounds> bounds;

		for (int cellID : cells)
		{
			int tileX = cellID % gridSize;
			int tileZ = cellID / gridSize;

			float expandedX0 = (tileX - m_fFakeBlendingOverlaySize) * cellSizeF;
			float expandedZ0 = (tileZ - m_fFakeBlendingOverlaySize) * cellSizeF;
			float expandedX1 = (tileX + 1 + m_fFakeBlendingOverlaySize) * cellSizeF;
			float expandedZ1 = (tileZ + 1 + m_fFakeBlendingOverlaySize) * cellSizeF;

			int x0 = max((int)expandedX0, 0);
			int z0 = max((int)expandedZ0, 0);
			int x1 = min((int)expandedX1, mapSize - 1);
			int z1 = min((int)expandedZ1, mapSize - 1);

			bounds.push_back({ x0, z0, x1, z1 });
			totalVerts += (x1 - x0) * (z1 - z0) * 6;
		}

		if (totalVerts <= 0) 
			continue;


		// TODO: different circle sizes per texture?
		MapFakeBlendingStrip strip;
		strip.texName = texName;
		strip.maskTexture = m_pCircleMask;

		m_device->CreateVertexBuffer(totalVerts * sizeof(MapVertex), 0, D3DFVF_MAPVERT, D3DPOOL_MANAGED, &strip.verts, nullptr);

		MapVertex* v;
		strip.verts->Lock(0, 0, (void**)&v, 0);
		int vi = 0;

		for (int i = 0; i < (int)cells.size(); i++)
		{
			int cellID = cells[i];
			int tileX = cellID % gridSize;
			int tileZ = cellID / gridSize;
			MapTileBounds& b = bounds[i];

			float centerX = (tileX + 0.5f) * cellSizeF;
			float centerZ = (tileZ + 0.5f) * cellSizeF;
			float circleSize = (1.0f + m_fFakeBlendingOverlaySize * 2.0f) * cellSizeF * 0.5f;

			for (int z = b.z0; z < b.z1; z++)
			{
				for (int x = b.x0; x < b.x1; x++)
				{
					int corners[4][2] = { {x,z},{x + 1,z},{x,z + 1},{x + 1,z + 1} };
					static int face[6] = { 0,1,2, 2,1,3 };

					for (int f = 0; f < 6; f++)
					{
						int px = corners[face[f]][0];
						int pz = corners[face[f]][1];
						if (px >= mapSize) px = mapSize - 1;
						if (pz >= mapSize) pz = mapSize - 1;

						float h = map.GetHeightMapPoint(pz * mapSize + px);


						float texScale = 1.0f / cellSizeF;
						float ru = (float)px * texScale;
						float rv = (float)pz * texScale;

						float mu = ((float)px - centerX) / circleSize * 0.5f + 0.5f;
						float mv = ((float)pz - centerZ) / circleSize * 0.5f + 0.5f;

						float lightLevel = CalculateLight(px, pz, mapSize);
						int lc = (int)(lightLevel * 255.0f);

						v[vi].x = px * gameScale;
						v[vi].y = h;
						v[vi].z = pz * gameScale;
						v[vi].diffuse = D3DCOLOR_XRGB(lc, lc, lc);
						v[vi].u = ru;
						v[vi].v = rv;
						v[vi].colorU = mu;
						v[vi].colorV = mv;
						vi++;
					}
				}
			}
		}

		strip.numVerts = vi;
		strip.verts->Unlock();
		m_fakeBlendStrips.push_back(strip);
	}
}

void eMapViewer::DestroyFakeBlending()
{
	for (auto& strip : m_fakeBlendStrips)
	{
		if (strip.verts)
		{
			strip.verts->Release();
			strip.verts = nullptr;
		}
	}
	m_fakeBlendStrips.clear();

	if (m_pCircleMask)
	{
		m_pCircleMask->Release();
		m_pCircleMask = nullptr;
	}
}

void eMapViewer::GenerateSelectionMesh()
{
	DestroySelectionMesh();

	if (m_selectedTiles.empty()) 
		return;

	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSize = (float)mapSize / (float)gridSize;
	float yOffset = 0.25f;
	DWORD color = D3DCOLOR_ARGB(120, 255, 0, 0);


	int totalVerts = 0;
	for (int tileID : m_selectedTiles) 
	{
		int tileX = tileID % gridSize;
		int tileZ = tileID / gridSize;
		int x0 = (int)(tileX * cellSize);
		int z0 = (int)(tileZ * cellSize);
		int x1 = (int)((tileX + 1) * cellSize);
		int z1 = (int)((tileZ + 1) * cellSize);
		if (x1 >= mapSize) 
			x1 = mapSize - 1;
		if (z1 >= mapSize)
			z1 = mapSize - 1;
		totalVerts += (x1 - x0) * (z1 - z0) * 6;
	}

	if (totalVerts <= 0)
		return;

	m_device->CreateVertexBuffer(totalVerts * sizeof(MapVertex), 0, D3DFVF_MAPVERT, D3DPOOL_MANAGED, &m_selectionMesh, nullptr);

	MapVertex* v;
	m_selectionMesh->Lock(0, 0, (void**)&v, 0);
	int vi = 0;

	for (int tileID : m_selectedTiles)
	{
		int tileX = tileID % gridSize;
		int tileZ = tileID / gridSize;
		int x0 = (int)(tileX * cellSize);
		int z0 = (int)(tileZ * cellSize);
		int x1 = (int)((tileX + 1) * cellSize);
		int z1 = (int)((tileZ + 1) * cellSize);
		if (x1 >= mapSize) 
			x1 = mapSize - 1;
		if (z1 >= mapSize) 
			z1 = mapSize - 1;

		for (int z = z0; z < z1; z++) 
		{
			for (int x = x0; x < x1; x++)
			{
				int corners[4][2] = { {x,z}, {x + 1,z}, {x,z + 1}, {x + 1,z + 1} };
				static int face[6] = { 0,1,2, 2,1,3 };
				for (int f = 0; f < 6; f++)
				{
					int cx = corners[face[f]][0];
					int cz = corners[face[f]][1];
					if (cx >= mapSize) cx = mapSize - 1;
					if (cz >= mapSize) cz = mapSize - 1;
					float h = map.GetHeightMapPoint(cz * mapSize + cx) + yOffset;
					v[vi++] = { cx * gameScale, h, cz * gameScale, color, 0, 0 };
				}
			}
		}
	}

	m_selectionMeshNumVertexes = vi;
	m_selectionMesh->Unlock();
}

void eMapViewer::DestroySelectionMesh()
{
	if (m_selectionMesh)
	{
		m_selectionMesh->Release();
		m_selectionMesh = nullptr;
		m_selectionMeshNumVertexes = 0;
	}
}

void eMapViewer::GeneratePassMapMesh(bool design)
{
	DestroyPassMapMesh(design);

	char* passData = map.GetPassMapData();

	if (design)
		passData = map.GetPassMapDesignData();

	if (!passData) 
		return;

	IDirect3DVertexBuffer9** mesh = &m_passMapMesh;

	if (design)
		mesh = &m_passMapDesignMesh;

	int mapSize = map.GetMapSize();
	int passSize = map.GetPassMapSize();
	float gameScale = MAP_BASESCALE;
	float passCellWorld = (float)(mapSize * gameScale) / (float)passSize;
	float yOffset = 2.0f;

	float numHeights = (float)mapSize / (float)passSize;

	int totalVerts = 0;
	for (int pz = 0; pz < passSize; pz++)
	{
		for (int px = 0; px < passSize; px++)
		{
			if ((unsigned char)passData[pz * passSize + px] == 0)
				continue;

			int x0 = (int)(px * numHeights);
			int z0 = (int)(pz * numHeights);
			int x1 = (int)((px + 1) * numHeights);
			int z1 = (int)((pz + 1) * numHeights);
			if (x1 >= mapSize) x1 = mapSize - 1;
			if (z1 >= mapSize) z1 = mapSize - 1;
			totalVerts += (x1 - x0) * (z1 - z0) * 6;
		}
	}

	if (totalVerts == 0) 
		return;

	m_device->CreateVertexBuffer(totalVerts * sizeof(MapVertex), 0,D3DFVF_MAPVERT, D3DPOOL_MANAGED, mesh, nullptr);

	MapVertex* v;
	(*mesh)->Lock(0, 0, (void**)&v, 0);
	int vi = 0;

	for (int pz = 0; pz < passSize; pz++)
	{
		for (int px = 0; px < passSize; px++)
		{
			unsigned char val = (unsigned char)passData[pz * passSize + px];
			if (val == 0) 
				continue;

			DWORD color = 0;

			for (unsigned int pw = 0; pw < map.m_passweights.weights.size(); pw++)
			{
				int index = map.m_passweights.weights[pw].index;

				if (index == val)
				{
					color = map.m_passweights.weights[pw].color;
					break;
				}
			}


			int x0 = (int)(px * numHeights);
			int z0 = (int)(pz * numHeights);
			int x1 = (int)((px + 1) * numHeights);
			int z1 = (int)((pz + 1) * numHeights);
			if (x1 >= mapSize) 
				x1 = mapSize - 1;
			if (z1 >= mapSize) 
				z1 = mapSize - 1;

			for (int z = z0; z < z1; z++)
			{
				for (int x = x0; x < x1; x++)
				{
					float h00 = map.GetHeightMapPoint(z * mapSize + x) + yOffset;
					float h10 = map.GetHeightMapPoint(z * mapSize + (x + 1)) + yOffset;
					float h01 = map.GetHeightMapPoint((z + 1) * mapSize + x) + yOffset;
					float h11 = map.GetHeightMapPoint((z + 1) * mapSize + (x + 1)) + yOffset;

					v[vi++] = { x * gameScale, h00, z * gameScale, color, 0, 0 };
					v[vi++] = { (x + 1) * gameScale, h10, z * gameScale, color, 0, 0 };
					v[vi++] = { x * gameScale, h01, (z + 1) * gameScale, color, 0, 0 };
					v[vi++] = { x * gameScale, h01, (z + 1) * gameScale, color, 0, 0 };
					v[vi++] = { (x + 1) * gameScale, h10, z * gameScale, color, 0, 0 };
					v[vi++] = { (x + 1) * gameScale, h11, (z + 1) * gameScale, color, 0, 0 };
				}
			}
		}
	}

	if (design)
		m_passMapDesignMeshNumVertexes = vi;
	else
		m_passMapMeshNumVertexes = vi;

	(*mesh)->Unlock();
}

void eMapViewer::DestroyPassMapMesh(bool design)
{
	IDirect3DVertexBuffer9* mesh = m_passMapMesh;
	if (design)
		mesh = m_passMapDesignMesh;

	if (mesh)
	{
		mesh->Release();
		mesh = nullptr;
		if (design)
			m_passMapDesignMeshNumVertexes = 0;
		else
			m_passMapMeshNumVertexes = 0;
	}
}

// NOTE: ai passmap seems to be completely different by calling RebuildMaps
			// buildings not present in either, likely automated?
			// no idea how the original algorhtihm worked
			/*
				  if ( v33 <= v69 )
				  {
					if ( v33 <= v59 / 2 )
					{
					  if ( v33 <= v59 / 3 )
					  {
						if ( v33 > 0 )
						  sub_5CBB70((_DWORD *)dword_76F4B0, v28, SLODWORD(v32), 16u);
					  }
					  else
					  {
						sub_5CBB70((_DWORD *)dword_76F4B0, v28, SLODWORD(v32), 32u);
					  }
					}
					else
					{
					  sub_5CBB70((_DWORD *)dword_76F4B0, v28, SLODWORD(v32), 64u);
					}
				  }
				  else
				  {
					sub_5CBB70((_DWORD *)dword_76F4B0, v28, SLODWORD(v32), 255u);
			*/



void eMapViewer::GeneratePassMap()
{
	int mapSize = map.GetMapSize();
	int passSize = map.GetPassMapSize();
	float hpPerPass = (float)mapSize / (float)passSize;
	char* passData = map.GetPassMapData();
	if (!passData)
		return;

	int mountainVal = 255;
	int subMountainVal = 192;
	int grassVal = 128;

	for (auto& pw : map.m_passweights.weights)
	{
		if (pw.name == "Mountains") mountainVal = pw.index;
		else if (pw.name == "Submountain") subMountainVal = pw.index;
		else if (pw.name == "Grass") grassVal = pw.index;
	}

	float mountainStartsAt = (float)map.m_passweights.MountainStartsAt;
	float subMountainStartsAt = (float)map.m_passweights.SubMountainStartsAt;

	memset(passData, 0, passSize * passSize);

	for (int pz = 0; pz < passSize; pz++)
	{
		for (int px = 0; px < passSize; px++)
		{
			int x0 = (int)(px * hpPerPass);
			int z0 = (int)(pz * hpPerPass);
			int x1 = (int)((px + 1) * hpPerPass);
			int z1 = (int)((pz + 1) * hpPerPass);
			if (x1 >= mapSize) x1 = mapSize - 1;
			if (z1 >= mapSize) z1 = mapSize - 1;

			float maxSlope = 0;
			for (int z = z0; z < z1; z++)
			{
				for (int x = x0; x < x1; x++)
				{
					float h = map.GetHeightMapPoint(z * mapSize + x);
					float hR = map.GetHeightMapPoint(z * mapSize + min(x + 1, mapSize - 1));
					float hD = map.GetHeightMapPoint(min(z + 1, mapSize - 1) * mapSize + x);
					float slopeX = fabsf(hR - h);
					float slopeZ = fabsf(hD - h);
					float slope = max(slopeX, slopeZ);
					if (slope > maxSlope) maxSlope = slope;
				}
			}

			unsigned char val = grassVal;

			if (maxSlope > mountainStartsAt)
				val = mountainVal;
			else if (maxSlope > subMountainStartsAt)
				val = subMountainVal;
			else if (maxSlope > 1.0f)
				val = grassVal;

			float h = map.GetHeightMapPoint(pz * passSize + px);
			if (h >= m_fPassMapBlockHeight)
				val = mountainVal;

			passData[pz * passSize + px] = val;
		}
	}

	if (m_bPassMapGenerateBorders)
	{
		for (int i = 0; i < passSize; i++)
		{
			passData[i] = mountainVal;
			passData[(passSize - 1) * passSize + i] = mountainVal;
			passData[i * passSize] = mountainVal;
			passData[i * passSize + passSize - 1] = mountainVal;
		}
	}

	GeneratePassMapMesh(false);
}

void eMapViewer::CreateColorMap()
{
	DestroyColorMap();
	int mapSize = map.GetMapSize();
	m_device->CreateTexture(mapSize, mapSize, 1, 0, D3DFMT_X8R8G8B8,
		D3DPOOL_MANAGED, &m_pColorMapTexture, nullptr);

	D3DLOCKED_RECT lr;
	m_pColorMapTexture->LockRect(0, &lr, nullptr, 0);
	unsigned char* dst = (unsigned char*)lr.pBits;
	char* colorMapPixels = map.GetColorMapPixels();

	for (int i = 0; i < mapSize * mapSize; i++) {
		int row = i / mapSize;
		int col = i % mapSize;
		unsigned char* pixel = dst + row * lr.Pitch + col * 4;

		pixel[0] = 255 - colorMapPixels[i * 4 + 2];
		pixel[1] = 255 - colorMapPixels[i * 4 + 1];
		pixel[2] = 255 - colorMapPixels[i * 4 + 0];
		pixel[3] = 255 - colorMapPixels[i * 4 + 3];

	}

	m_pColorMapTexture->UnlockRect(0);
}

void eMapViewer::DestroyColorMap()
{
	if (m_pColorMapTexture)
	{
		m_pColorMapTexture->Release();
		m_pColorMapTexture = nullptr;
	}
}

void eMapViewer::RenderHeightMap()
{
	if (m_heightMapMesh.empty())
		return;

	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_device->SetRenderState(D3DRS_ZENABLE, TRUE);
	m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	m_device->SetFVF(D3DFVF_MAPVERT);

	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	m_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);

	m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

	m_device->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	m_device->SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

	if (m_bDrawShading)
	{
		m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		m_device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
		m_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
	}
	else
	{

		m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		m_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
	}

	if (m_pColorMapTexture && m_bDrawColorMap) {
		m_device->SetTexture(1, m_pColorMapTexture);
		m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
		m_device->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		m_device->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
		m_device->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
		m_device->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
	}
	else {
		m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	}

	for (auto& tm : m_heightMapMesh)
	{
		if (!tm.verts)
			continue;

		auto it = m_tileTextures.find(tm.texName);
		m_device->SetTexture(0, (it != m_tileTextures.end()) ? it->second : nullptr);
		m_device->SetStreamSource(0, tm.verts, 0, sizeof(MapVertex));
		m_device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, tm.numVerts / 3);
	}

	m_device->SetTexture(0, nullptr);

}

void eMapViewer::RenderFakeBlending()
{
	if (!m_bDrawFakeBlending)
		return;

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);


	m_device->SetTextureStageState(0, D3DTSS_COLOROP, m_bDrawShading ? D3DTOP_MODULATE : D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE); 
	m_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);

	m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT); 
	m_device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);  
	m_device->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);

	m_device->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
	m_device->SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

	m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

	for (auto& strip : m_fakeBlendStrips)
	{
		if (!strip.verts) continue;

		auto it = m_tileTextures.find(strip.texName);
		m_device->SetTexture(0, (it != m_tileTextures.end()) ? it->second : nullptr);
		m_device->SetTexture(1, strip.maskTexture);

		m_device->SetStreamSource(0, strip.verts, 0, sizeof(MapVertex));
		m_device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, strip.numVerts / 3);
	}

	m_device->SetTexture(0, nullptr);
	m_device->SetTexture(1, nullptr);
	m_device->SetTexture(2, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	m_device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	m_device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	m_device->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
	m_device->SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
}

void eMapViewer::RenderTileGrid()
{
	if (!m_tileGridMesh)
		return;

	if (!m_bDrawGrid)
		return;

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_ZENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	m_device->SetFVF(D3DFVF_MAPVERT);
	m_device->SetStreamSource(0, m_tileGridMesh, 0, sizeof(MapVertex));
	m_device->DrawPrimitive(D3DPT_LINELIST, 0, m_tileGridMeshNumVertexes / 2);

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

void eMapViewer::RenderSelection()
{
	if (!m_selectionMesh)
		return;

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);

	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);

	m_device->SetFVF(D3DFVF_MAPVERT);
	m_device->SetStreamSource(0, m_selectionMesh, 0, sizeof(MapVertex));
	m_device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, m_selectionMeshNumVertexes / 3);

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

void eMapViewer::RenderPassMap(bool design)
{
	bool* flag = &m_bDrawPassMap;
	IDirect3DVertexBuffer9* mesh = m_passMapMesh;
	int numVerts = m_passMapMeshNumVertexes;
	if (design)
	{
		flag = &m_bDrawPassMapDesign;
		mesh = m_passMapDesignMesh;
		numVerts = m_passMapDesignMeshNumVertexes;
	}
	
	if (!mesh)
		return;

	if (!*flag)
		return;

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);

	m_device->SetFVF(D3DFVF_MAPVERT);
	m_device->SetStreamSource(0, mesh, 0, sizeof(MapVertex));
	m_device->DrawPrimitive(D3DPT_TRIANGLELIST, 0, numVerts / 3);

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

void eMapViewer::RenderWaterMap()
{
	if (!m_bDrawWatermap)
		return;

	int mapSize = map.GetMapSize();
	int gridSize = map.GetGridSize();
	float gameScale = MAP_BASESCALE;
	float cellSize = (float)mapSize / (float)gridSize;

	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
	m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	m_device->SetFVF(D3DFVF_VERT);

	XMMATRIX identity = XMMatrixIdentity();
	XMFLOAT4X4 worldF;
	XMStoreFloat4x4(&worldF, identity);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);

	for (int z = 0; z < gridSize; z++)
	{
		for (int x = 0; x < gridSize; x++)
		{
			int ID = z * gridSize + x;
			float waterLevel = map.GetWaterMapPoint(ID);
			unsigned char waterFlags = map.GetWaterMapFlags(ID);
			if (waterLevel <= 0.0f)
				continue;

			float x0 = x * cellSize * gameScale;
			float z0 = z * cellSize * gameScale;
			float x1 = (x + 1) * cellSize * gameScale;
			float z1 = (z + 1) * cellSize * gameScale;
			float y = waterLevel;

			DWORD color = D3DCOLOR_ARGB(100, 0, 80, 200);
			if (waterFlags & 1)
				color = D3DCOLOR_ARGB(100, 0, 150, 255);

			Vertex verts[6] = {
				{ x0, y, z0, color, 0, 0 },
				{ x1, y, z0, color, 1, 0 },
				{ x0, y, z1, color, 0, 1 },
				{ x0, y, z1, color, 0, 1 },
				{ x1, y, z0, color, 1, 0 },
				{ x1, y, z1, color, 1, 1 },
			};

			m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, verts, sizeof(Vertex));
		}
	}

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

void eMapViewer::RenderWorldNodes()
{
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetFVF(D3DFVF_MODELVERT);

	for (auto& WorldNode : map.m_vecWorldNodes)
	{
		RenderNode(&WorldNode.root, nullptr);
		for (auto& child : WorldNode.nodes)
		{
			RenderNode(&child, &WorldNode.root);
		}

		
	}

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
}

void eMapViewer::RenderWorldObjects()
{
	if (!m_bDrawWorldObjects)
		return;


	for (auto& WorldObject : map.m_vecWorldObjects)
	{
		RenderObject(&WorldObject);
	}
}

void eMapViewer::RenderCube(Vector& pos, DWORD color, float size)
{
	if (!m_device)
		return;

	float vert = size;

	Vector scale = { 1.0f, 1.0f, 1.0f };

	Vertex verts[36] =
	{
		{-vert, -vert, -vert, color, 0,1}, {-vert, +vert, -vert, color, 0,0}, {+vert, +vert, -vert, color, 1,0},
		{-vert, -vert, -vert, color, 0,1}, {+vert, +vert, -vert, color, 1,0}, {+vert, -vert, -vert, color, 1,1},
		{+vert, -vert, +vert, color, 0,1}, {+vert, +vert, +vert, color, 0,0}, {-vert, +vert, +vert, color, 1,0},
		{+vert, -vert, +vert, color, 0,1}, {-vert, +vert, +vert, color, 1,0}, {-vert, -vert, +vert, color, 1,1},
		{-vert, -vert, +vert, color, 0,1}, {-vert, +vert, +vert, color, 0,0}, {-vert, +vert, -vert, color, 1,0},
		{-vert, -vert, +vert, color, 0,1}, {-vert, +vert, -vert, color, 1,0}, {-vert, -vert, -vert, color, 1,1},
		{+vert, -vert, -vert, color, 0,1}, {+vert, +vert, -vert, color, 0,0}, {+vert, +vert, +vert, color, 1,0},
		{+vert, -vert, -vert, color, 0,1}, {+vert, +vert, +vert, color, 1,0}, {+vert, -vert, +vert, color, 1,1},
		{-vert, +vert, -vert, color, 0,0}, {-vert, +vert, +vert, color, 0,1}, {+vert, +vert, +vert, color, 1,1},
		{-vert, +vert, -vert, color, 0,0}, {+vert, +vert, +vert, color, 1,1}, {+vert, +vert, -vert, color, 1,0},
		{-vert, -vert, +vert, color, 0,0}, {-vert, -vert, -vert, color, 0,1}, {+vert, -vert, -vert, color, 1,1},
		{-vert, -vert, +vert, color, 0,0}, {+vert, -vert, -vert, color, 1,1}, {+vert, -vert, +vert, color, 1,0},
	};


	XMMATRIX world = XMMatrixTranslation(pos.X, pos.Y, pos.Z) * XMMatrixScaling(scale.X, scale.Y, scale.Z);
	XMFLOAT4X4 worldF;
	XMStoreFloat4x4(&worldF, world);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);

	m_device->SetTexture(0, nullptr);
	m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	m_device->SetRenderState(D3DRS_LIGHTING, FALSE);

	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	m_device->SetFVF(D3DFVF_VERT);
	m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 12, verts, sizeof(Vertex));
	m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);

	XMMATRIX identity = XMMatrixIdentity();
	XMStoreFloat4x4(&worldF, identity);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);
}

void eMapViewer::RenderModel(WorldNodeInfo* node, WorldNodeInfo* root, WorldObjectInfo* object, ModelServerEntry* serverEntry, Vector* drawPos)
{
	if (!m_device)
		return;

	auto it = modelLoader.m_models.find(serverEntry->file);
	if (it == modelLoader.m_models.end())
		return;

	Miracle3DModelEntry& model = it->second;

	Quat rot = {};
	Vector pos = {};
	Vector scaleFactor = { 1.0f, 1.0f, 1.0f };
	XMMATRIX rotation = {};
	XMMATRIX rootRotation = {};
	if (node)
	{
		rot = { -node->rot.X, -node->rot.Z, -node->rot.Y, node->rot.W };
		scaleFactor = node->scale;
		if (drawPos)
			pos = *drawPos;
		else
		{
			pos.X = node->org.X;
			pos.Z = node->org.Y;
			if (node->orgRel)
			{
				pos.Y = GetHeightmapPoint(pos.X, pos.Z);
				pos.Y += node->org.Z;
			}
			else
				pos.Y = node->org.Z;
		}

		if (root)
		{
			Quat rotRoot = { -root->rot.X, -root->rot.Z, -root->rot.Y, root->rot.W };
			XMVECTOR quatRoot = XMVectorSet(rotRoot.X, rotRoot.Y, rotRoot.Z, rotRoot.W);
			XMMATRIX parentRotation = XMMatrixRotationQuaternion(quatRoot);

			XMVECTOR quatChild = XMVectorSet(rot.X, rot.Y, rot.Z, rot.W);
			XMMATRIX childRotation = XMMatrixRotationQuaternion(quatChild);

			rotation = childRotation * parentRotation;
		}
		else
		{
			XMVECTOR quat = XMVectorSet(rot.X, rot.Y, rot.Z, rot.W);
			rotation = XMMatrixRotationQuaternion(quat);
		}
	}
	else
	{
		pos.X = object->base.pos.X;
		pos.Y = object->base.pos.Z;
		pos.Z = object->base.pos.Y;

		float angleRad = object->base.angle * (XM_PI / 180.0f);
		rotation = XMMatrixRotationY(angleRad);
	}

	Vector scaleVal = { scaleFactor.X, scaleFactor.Y, scaleFactor.Z };


	// 766.581 368.698 1390.157

	XMMATRIX position = XMMatrixTranslation(pos.X, pos.Y, pos.Z);
	XMMATRIX scale = XMMatrixScaling(scaleVal.X, scaleVal.Z, scaleVal.Y);

	XMMATRIX world = scale * rotation * position;
	XMFLOAT4X4 worldF;
	XMStoreFloat4x4(&worldF, world);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);

	if (model.pTexture)
	{
		m_device->SetTexture(0, model.pTexture);

		m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);

		m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		m_device->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
		m_device->SetRenderState(D3DRS_ALPHAREF, 128);
		m_device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
	}
	else
	{
		// use fake lighting if no texture
		m_device->SetTexture(0, nullptr);
		m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
		m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
		m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	}
	m_device->SetFVF(D3DFVF_MODELVERT);
	m_device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, model.numVerts, model.numFaces, model.faces.get(), D3DFMT_INDEX16, model.vertexes.get(), sizeof(ModelVertex));

	XMMATRIX identity = XMMatrixIdentity();
	XMStoreFloat4x4(&worldF, identity);
	m_device->SetTransform(D3DTS_WORLD, (D3DMATRIX*)&worldF);
}


void eMapViewer::RenderNode(WorldNodeInfo* node, WorldNodeInfo* root)
{
	Vector drawPos = {};
	GetNodeDrawPos(node, root, drawPos);

	float size = 2.5f;
	if (root)
		size = 1.5f;

	if (m_bDrawWorldNodes)
		RenderCube(drawPos, WorldNode_GetNodeColor(node->nodeClass), size);
	
	if (node->nodeClass == NodeClass_StaticModel && m_bDrawStaticModels)
	{
		if (!node->modelCached)
		{
			node->modelCached = true;
			node->modelFound = map.GetModelServerEntry(node->id, &node->modelCache);
		}

		if (node->modelFound)
			RenderModel(node, root, nullptr, &node->modelCache, &drawPos);
	}
}
void eMapViewer::RenderObject(WorldObject* object)
{
	//printf("Object: Trying to render %ws %ws\n", object->base.name.c_str(), object->base.ModelName.c_str());

	WorldObjectInfo* info = &object->root;

	if (!info->base.ModelName.empty())
	{
		if (!info->modelCached)
		{
			info->modelCached = true;
			info->modelFound = map.GetModelServerEntry(info->base.ModelName, &info->modelCache);
		}
		if (info->modelFound)
			RenderModel(nullptr, nullptr, info, &info->modelCache, nullptr);
	}

	for (auto& child : object->children)
		RenderObject(&child);

}
void eMapViewer::OnMapLoaded()
{
	GenerateHeightMapMesh();
	GenerateTileGridMesh();
	LoadTileTextures();
	LoadShaderTextures();
	GenerateFakeBlending();
	CreateColorMap();
	SetDefaultMapCameraView();
	GeneratePassMapMesh(false);
	GeneratePassMapMesh(true);

	m_fHeightMapMin = map.GetMinHeight();
	m_fHeightMapMax = map.GetMaxHeight();
	m_bMapLoaded = true;
}

void eMapViewer::DrawMainBar()
{
	float menuBarHeight = 0;
	if (ImGui::BeginMainMenuBar())
	{
		menuBarHeight = ImGui::GetFrameHeight();
		if (ImGui::BeginMenu("File"))
		{

			if (ImGui::MenuItem("Open..."))
			{
				OpenMap();
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Quit"))
			{
				PostQuitMessage(0);
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Windows"))
		{
			ImGui::MenuItem("Map Info", "", &m_bMapInfo);
			ImGui::MenuItem("Sidebar", "", &m_bSidebar);
			ImGui::MenuItem("Grid Tool", "", &m_bGridEditor);
			ImGui::MenuItem("World Nodes", "", &m_bWorldNodeList);
			ImGui::MenuItem("World Objects", "", &m_bWorldObjectList);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Display"))
		{
			ImGui::MenuItem("World Nodes", "", &m_bDrawWorldNodes);
			ImGui::MenuItem("World Objects", "", &m_bDrawWorldObjects);
			ImGui::MenuItem("World Node Names", "", &m_bDrawWorldNodeNames);
			ImGui::MenuItem("Static Models", "", & m_bDrawStaticModels);
			ImGui::MenuItem("Grid", "", &m_bDrawGrid);

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Options"))
		{
			ImGui::MenuItem("Shading", "", &m_bDrawShading);
			if (ImGui::MenuItem("Texture Blending", "", &m_bDrawFakeBlending, !m_bDrawColorMap))
			{
				GenerateFakeBlending();
			}
			ImGui::MenuItem("Color Map", "", &m_bDrawColorMap, !m_bDrawFakeBlending);
			if (ImGui::MenuItem("Pass Map", "", &m_bDrawPassMap))
			{
				GeneratePassMapMesh(false);
			}
			if (ImGui::MenuItem("Pass Map Design", "", &m_bDrawPassMapDesign))
			{
				GeneratePassMapMesh(true);
			}
			ImGui::MenuItem("Water Map", "", &m_bDrawWatermap);
			ImGui::EndMenu();
		}

		ImGui::Separator();

		if (m_bMapLoaded)
		{
			ImGui::MenuItem(map.GetCleanMapName().c_str(), NULL, false, false);
			ImGui::Separator();
		}

		static char fps[128] = {};
		sprintf_s(fps, sizeof(fps), "%.2f FPS", ImGui::GetIO().Framerate);
		ImGui::MenuItem(fps, NULL, false, false);
		ImGui::Separator();
		ImGui::MenuItem(szStatusText, NULL, false, false);
		ImGui::EndMainMenuBar();
	}

	ImGui::SetNextWindowPos(ImVec2(0, menuBarHeight));
	ImGui::SetNextWindowSize(ImVec2((float)ImGui::GetIO().DisplaySize.x, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	if (ImGui::Begin("##toolbarr", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |ImGuiWindowFlags_NoMove 
		| ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings))
	{
		m_fToolbarHeight = ImGui::GetFrameHeight() + 10.0f;
		DrawToolbar();
	}
	ImGui::End();
	ImGui::PopStyleVar(2);

	if (m_bSidebar)
	{
		ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.8515f, menuBarHeight + m_fToolbarHeight));
		ImGui::SetNextWindowSize(ImVec2((float)ImGui::GetIO().DisplaySize.x * 0.15f, ImGui::GetIO().DisplaySize.y - menuBarHeight - m_fToolbarHeight));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		if (ImGui::Begin("##sidebar", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings))
		{
			DrawSidebar();
		}
		ImGui::End();
		ImGui::PopStyleVar(2);
	}

}


void eMapViewer::DrawMapInfo()
{
	if (!m_bMapLoaded)
		return;

	if (!m_bMapInfo)
		return;

	static int location = 0;
	ImGuiIO& io = ImGui::GetIO();
	ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
		| ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoMouseInputs;

	const float PAD = 10.0f;
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImVec2 work_pos = viewport->WorkPos; // Use work area to avoid menu-bar/task-bar, if any!
	ImVec2 work_size = viewport->WorkSize;
	ImVec2 window_pos, window_pos_pivot;
	window_pos.x = (location & 1) ? (work_pos.x + work_size.x - PAD) : (work_pos.x + PAD);
	window_pos.y = (location & 2) ? (work_pos.y + work_size.y - PAD) : (work_pos.y + PAD + m_fToolbarHeight);
	window_pos_pivot.x = (location & 1) ? 1.0f : 0.0f;
	window_pos_pivot.y = (location & 2) ? 1.0f : 0.0f;
	ImGui::SetNextWindowPos(window_pos, ImGuiCond_Always, window_pos_pivot);
	window_flags |= ImGuiWindowFlags_NoMove;

	ImGui::SetNextWindowBgAlpha(0.65f); // Transparent background
	if (ImGui::Begin("Map Info", &m_bMapInfo, window_flags))
	{

		ImGui::Text("Level Size: %d", map.GetLevelSize());
		ImGui::Text("Size: %d x %d", map.GetMapSize(), map.GetMapSize());
		ImGui::Text("Grid Size: %d x %d", map.GetGridSize(), map.GetGridSize());
		ImGui::Text("Heightmap Points: %d", map.GetHeightMapPointNum() / 4);
		ImGui::Text("Max Height: %f Min Height: %f", map.GetMaxHeight(), map.GetMinHeight());
		ImGui::Text("Waterlevel: %f", map.GetWaterLevel());
		ImGui::Text("Nodes: %d", map.m_vecWorldNodes.size());
		ImGui::Text("Objects: %d", map.m_vecWorldObjects.size());
		ImGui::Text("Loaded tile info: %d", map.GetTiles().tiles.size());
		ImGui::Text("Selected tiles: %d", m_selectedTiles.size());
		ImGui::Text("Brush tiles: %d", m_brushTiles.size());

		ImGui::Separator();
		ImGui::Text("Camera: %.2f %.2f %.2f", TheCamera.pos.X, TheCamera.pos.Y, TheCamera.pos.Z);
	}
	ImGui::End();

	
}

void eMapViewer::DrawGridEditor()
{
	if (!m_bMapLoaded)
		return;

	if (!m_bGridEditor)
		return;
	ImGui::SetNextWindowSize({ 75 * ImGui::GetFontSize(), 45 * ImGui::GetFontSize() }, ImGuiCond_Once);
	ImGui::Begin("Grid Editor", &m_bGridEditor);
	DrawGridTab();
		//if (ImGui::BeginTabBar("##tabs"))
		//{
		//	if (ImGui::BeginTabItem("Grid"))
		//	{
		//		DrawGridTab();
		//		ImGui::EndTabItem();
		//	}
		//	if (ImGui::BeginTabItem("Camera"))
		//	{
		//		DrawCameraTab();
		//		ImGui::EndTabItem();
		//	}
		//	if (ImGui::BeginTabItem("World"))
		//	{
		//		DrawWorldTab();
		//		ImGui::EndTabItem();
		//	}
		//}
		//ImGui::EndTabBar();

	ImGui::End();
}

void eMapViewer::DrawToolbar()
{
	ImGui::Text("Mode"); ImGui::SameLine();
	ImGui::RadioButton("None", &m_nMouseMode, MM_None); ImGui::SameLine();
	ImGui::RadioButton("Select", &m_nMouseMode, MM_Select); ImGui::SameLine();
	ImGui::RadioButton("Brush", &m_nMouseMode, MM_Brush);

	if (m_nMouseMode != MM_Brush)
		return;

	ImGui::SameLine();
	ImGui::TextDisabled("|");
	ImGui::SameLine();

	static const char* brushModeNames[] = { "Raise", "Lower", "Flatten", "Texture", "Passmap", "Pass Design"};
	ImGui::PushItemWidth(120.0f);
	ImGui::Combo("##brushmode", &m_nBrushMode, brushModeNames, IM_ARRAYSIZE(brushModeNames));
	ImGui::PopItemWidth();

	ImGui::SameLine();
	ImGui::TextDisabled("|");
	ImGui::SameLine();

	ImGui::Checkbox("Circle", &m_bBrushIsCircle);
	ImGui::SameLine();

	ImGui::PushItemWidth(80.0f);
	ImGui::SliderFloat("##size", &m_fBrushSize, 0.1f, 256.0f, "Size: %.3f");
	ImGui::SameLine();

	if (m_nBrushMode != HBM_Texture)
	{
		ImGui::SliderFloat("##str", &m_fBrushStrength, 0.1f, m_fMaxBrushStrength, "Str: %.3f");
		ImGui::SameLine();
	}
	ImGui::PopItemWidth();

	if (m_nBrushMode == HBM_Texture)
	{
		ImGui::TextDisabled("|");
		ImGui::SameLine();
		DrawToolbar_TexturePicker();
	}
	else if (m_nBrushMode == HBM_Passmap || m_nBrushMode == HBM_PassmapDesign)
	{
		ImGui::TextDisabled("|");
		ImGui::SameLine();

		// Find current name
		std::string currentName = "Custom";
		DWORD currentColor = 0;
		for (auto& pw : map.m_passweights.weights)
		{
			if (pw.index == m_nPassWeightIndex)
			{
				currentName = pw.name;
				currentColor = pw.color;
				break;
			}
		}


		float cr = ((currentColor >> 16) & 0xFF) / 255.0f;
		float cg = ((currentColor >> 8) & 0xFF) / 255.0f;
		float cb = (currentColor & 0xFF) / 255.0f;

		float fh = ImGui::GetFrameHeight();

		ImGui::ColorButton("##passpreview", ImVec4(cr, cg, cb, 1.0f), 0, ImVec2(fh, fh));//ImVec2(14, -FLT_MAX));
		ImGui::SameLine();

		ImGui::PushItemWidth(160.0f);
		if (ImGui::BeginCombo("##passweight", currentName.c_str()))
		{
			for (auto& pw : map.m_passweights.weights)
			{
				DWORD c = pw.color;
				float r = ((c >> 16) & 0xFF) / 255.0f;
				float g = ((c >> 8) & 0xFF) / 255.0f;
				float b = (c & 0xFF) / 255.0f;

				ImGui::ColorButton(("##pw" + pw.name).c_str(), ImVec4(r, g, b, 1.0f), 0, ImVec2(fh / 2, fh / 2));
				ImGui::SameLine();

				bool selected = (pw.index == m_nPassWeightIndex);
				if (ImGui::Selectable(pw.name.c_str(), selected))
					m_nPassWeightIndex = pw.index;
				if (selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::PopItemWidth();
	}
}

void eMapViewer::DrawToolbar_TexturePicker()
{
	auto texIt = m_tileTextures.find(m_strSelectedTileTexture);
	if (texIt != m_tileTextures.end() && texIt->second)
	{
		ImGui::Image((ImTextureID)texIt->second, ImVec2(16, 16));
		ImGui::SameLine();
	}

	if (ImGui::Button("Pick Texture"))
		ImGui::OpenPopup("PickTexturePopup");

	if (ImGui::BeginPopup("PickTexturePopup"))
	{
		ImGui::BeginChild("##texlist", ImVec2(250, 300));

		float size = 40.0f;
		float windowWidth = ImGui::GetContentRegionAvail().x;
		int columns = (int)(windowWidth / (size + 8.0f));
		if (columns < 1) columns = 1;

		int col = 0;
		for (auto& [name, tex] : m_tileTextures)
		{
			if (!tex)
				continue;

			ImGui::PushID(name.c_str());

			bool isSelected = (name == m_strSelectedTileTexture);
			if (isSelected)
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));

			if (ImGui::ImageButton("##picker", (ImTextureID)tex, ImVec2(size, size)))
			{
				m_strSelectedTileTexture = name;
				ImGui::CloseCurrentPopup();
			}

			if (isSelected)
				ImGui::PopStyleColor();

			if (ImGui::IsItemHovered())
			{
				std::string tipName(name.begin(), name.end());
				ImGui::SetTooltip("%s", tipName.c_str());
			}

			ImGui::PopID();

			col++;
			if (col < columns)
				ImGui::SameLine();
			else
				col = 0;
		}

		ImGui::EndChild();
		ImGui::EndPopup();
	}

	ImGui::SameLine();
}

void eMapViewer::DrawSidebar()
{
	if (ImGui::CollapsingHeader("Snapshot"))
	{
		static char buff[256];
		sprintf(buff, "Passmap (%d x %d)", map.GetPassMapSize(), map.GetPassMapSize());
		ImGui::RadioButton(buff, &m_nSnapshotMode, SM_Passmap);
		sprintf(buff, "Default (%d x %d)", map.GetMapSize(), map.GetMapSize());
		ImGui::RadioButton(buff, &m_nSnapshotMode, SM_Default);
		sprintf(buff, "Minimap (%d x %d)", 1024, 1024);
		ImGui::RadioButton(buff, &m_nSnapshotMode, SM_Minimap);
		sprintf(buff, "Minimap+ (%d x %d)", 2048, 2048);
		ImGui::RadioButton(buff, &m_nSnapshotMode, SM_MinimapPlus);



		if (ImGui::Button("Take", { -FLT_MIN, 0 }))
		{
			TakeMapSnapshot();
			ImGui::CloseCurrentPopup();
		}
	}
	if (ImGui::CollapsingHeader("Game Objects"))
	{
		static char filter[128] = "";
		ImGui::InputText("Filter", filter, sizeof(filter));

		ImGui::BeginChild("##gameobjects", ImVec2(0, 0));

		if (filter[0] != 0)
		{
			// list view
			for (auto& [name, entry] : map.m_gameObjectMap)
			{
				std::string nameA(name.begin(), name.end());
				if (nameA.find(filter) == std::string::npos)
					continue;
				if (ImGui::Selectable(nameA.c_str(), m_selectedGameObject == name))
					m_selectedGameObject = name;
			}
		}
		else
		{
			// tree view
			DrawGameObjectTree(map.m_gameObjectRoot);
		}

		ImGui::EndChild();
	}
}


void eMapViewer::DrawGridTab()
{
	if (!m_bMapLoaded) 
		return;
	TileMapInfo& tiles = map.GetTiles();
	int gridSize = map.GetGridSize();
	float regionW = ImGui::GetContentRegionAvail().x;
	ImGui::BeginChild("MapGrid", ImVec2(regionW * 0.65f, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
	{
		ImVec2 origin = ImGui::GetCursorScreenPos();
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::InvisibleButton("##gridview", ImVec2(gridSize * m_fCellSize, gridSize * m_fCellSize));
		bool hovered = ImGui::IsItemHovered();
		bool active = ImGui::IsItemActive();

		//ImGui::Dummy(ImVec2(gridSize * cellSize, gridSize * cellSize));

		// grid view itself
		if (m_nGridEditorMode == GM_Tiles)
		{
			ImVec2 mouse = ImGui::GetMousePos();
			for (int tileZ = 0; tileZ < gridSize; tileZ++)
			{
				for (int tileX = 0; tileX < gridSize; tileX++) 
				{
					int ID = tileZ * gridSize + tileX;
					ImVec2 p0(origin.x + tileX * m_fCellSize, origin.y + tileZ * m_fCellSize);
					ImVec2 p1(p0.x + m_fCellSize, p0.y + m_fCellSize);
					auto texIt = m_tileTextures.find(tiles.tiles[ID].tileName);
					if (texIt != m_tileTextures.end() && texIt->second)
					{
						draw->AddImage((ImTextureID)texIt->second, p0, p1);

						if (hovered && mouse.x >= p0.x && mouse.x < p1.x &&
							mouse.y >= p0.y && mouse.y < p1.y)
						{
							std::string tipName(texIt->first.begin(), texIt->first.end());
							ImGui::SetTooltip("%d - %s", ID, tipName.c_str());

							if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
							{
								m_strSelectedTileTexture = texIt->first;
							}
						}
					}
					else
						printf("Failed to find %ws\n", tiles.tiles[ID].tileName);
						
				}
			}
		}
		else if (m_nGridEditorMode == GM_Heightmap) 
		{
			int mapSize = map.GetMapSize();
			float minH = map.GetMinHeight();
			float maxH = map.GetMaxHeight();
			float range = maxH - minH;
			if (range < 0.001f)
				range = 1.0f;
			float pixelSize = m_fCellSize / ((float)mapSize / (float)gridSize);

			for (int z = 0; z < mapSize; z++) 
			{
				for (int x = 0; x < mapSize; x++) 
				{
					float h = map.GetHeightMapPoint(z * mapSize + x);
					int color = (int)(((h - m_fHeightMapMin) / (m_fHeightMapMax - m_fHeightMapMin)) * 255.0f);
					if (color < 0) 
						color = 0;
					if (color > 255) 
						color = 255;

					ImVec2 p0(origin.x + x * pixelSize, origin.y + z * pixelSize);
					ImVec2 p1(p0.x + pixelSize, p0.y + pixelSize);
					draw->AddRectFilled(p0, p1, IM_COL32(color, color, color, 255));
				}
			}
		}
		else if (m_nGridEditorMode == GM_Colormap)
		{
			int mapSize = map.GetMapSize();
			float pixelSize = m_fCellSize / ((float)mapSize / (float)gridSize);
			char* pixels = map.GetColorMapPixels();

			for (int z = 0; z < mapSize; z++) {
				for (int x = 0; x < mapSize; x++) {
					int ID = (z * mapSize + x) * 4;
					unsigned char b = 255 - pixels[ID + 2];
					unsigned char g = 255 - pixels[ID + 1];
					unsigned char r = 255 - pixels[ID + 0];
					unsigned char a = 255 - pixels[ID + 3];

					ImVec2 p0(origin.x + x * pixelSize, origin.y + z * pixelSize);
					ImVec2 p1(p0.x + pixelSize, p0.y + pixelSize);
					draw->AddRectFilled(p0, p1, IM_COL32(r, g, b, 255));
				}
			}
		}
		else if (m_nGridEditorMode == GM_Passmap || m_nGridEditorMode == GM_PassmapDesign)
		{
			int passSize = map.GetPassMapSize();
			char* passData = map.GetPassMapData();
			if (m_nGridEditorMode == GM_PassmapDesign)
				passData = map.GetPassMapDesignData();

			float pixelSize = (gridSize * m_fCellSize) / (float)passSize;

			for (int z = 0; z < passSize; z++)
			{
				for (int x = 0; x < passSize; x++) 
				{
					unsigned char val = (unsigned char)passData[z * passSize + x];
					unsigned char r = 0;
					unsigned char g = 0;
					unsigned char b = 0;

					// colored passmap doesnt look good after a while in grid view, optional
					if (m_bGridViewPassmapColor)
					{

						for (unsigned int pw = 0; pw < map.m_passweights.weights.size(); pw++)
						{
							int index = map.m_passweights.weights[pw].index;

							if (index == val)
							{
								DWORD color = map.m_passweights.weights[pw].color;
								r = (color >> 16) & 0xFF;
								g = (color >> 8) & 0xFF;
								b = color & 0xFF;

								break;
							}
						}

					}
					else
					{

						r = val;
						g = val;
						b = val;
					}

	
					ImVec2 p0(origin.x + x * pixelSize, origin.y + z * pixelSize);
					ImVec2 p1(p0.x + pixelSize, p0.y + pixelSize);
					draw->AddRectFilled(p0, p1, IM_COL32(r, g, b, 255));
				}
			}
		}
		else if (m_nGridEditorMode == GM_Watermap)
		{
			float maxWater = 0.0f;
			for (int i = 0; i < gridSize * gridSize; i++)
			{
				if (map.GetWaterMapPoint(i) > maxWater)
					maxWater = map.GetWaterMapPoint(i);
			}
			if (maxWater < 0.001f)
				maxWater = 1.0f;

			for (int tileZ = 0; tileZ < gridSize; tileZ++)
			{
				for (int tileX = 0; tileX < gridSize; tileX++)
				{
					int ID = tileZ * gridSize + tileX;
					float waterLevel = map.GetWaterMapPoint(ID);
					unsigned char waterFlags = map.GetWaterMapFlags(ID);

					ImVec2 p0(origin.x + tileX * m_fCellSize, origin.y + tileZ * m_fCellSize);
					ImVec2 p1(p0.x + m_fCellSize, p0.y + m_fCellSize);



					ImU32 color = IM_COL32(0, 80, 200, 255);
					if (waterFlags & 1)
						color = IM_COL32(0, 155, 200, 255);

					if (waterLevel > 0.0f)
					{
						draw->AddRectFilled(p0, p1, color);
					}
					else
					{
						draw->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 255));
					}

					if (hovered)
					{
						ImVec2 mouse = ImGui::GetMousePos();
						if (mouse.x >= p0.x && mouse.x < p1.x && mouse.y >= p0.y && mouse.y < p1.y)
						{
							ImGui::SetTooltip("[%d,%d] Water: %.2f Flags: %d", tileX, tileZ, waterLevel, waterFlags);
						}
					}
				}
			}
			}
		// selection
		for (int tileID : m_selectedTiles)
		{
			int tileX = tileID % gridSize;
			int tileZ = tileID / gridSize;
			ImVec2 p0(origin.x + tileX * m_fCellSize, origin.y + tileZ * m_fCellSize);
			ImVec2 p1(p0.x + m_fCellSize, p0.y + m_fCellSize);
			draw->AddRectFilled(p0, p1, IM_COL32(255, 0, 0, 80));
			draw->AddRect(p0, p1, IM_COL32(255, 0, 0, 200));
		}

		// grid
		if (m_bGridEditorViewGrid)
		{
			ImU32 standardCol = IM_COL32(255, 255, 0, 80);
			ImU32 passmapCol = IM_COL32(255, 255, 255, 80);

			ImU32 color = standardCol;
			float gridTileSize = m_fCellSize;
			int  gridTiles = gridSize;

			for (int i = 0; i <= gridTiles; i++)
			{
				float x = origin.x + i * gridTileSize;
				float z = origin.y + i * gridTileSize;
				draw->AddLine(ImVec2(x, origin.y), ImVec2(x, origin.y + gridTiles * gridTileSize), color);
				draw->AddLine(ImVec2(origin.x, z), ImVec2(origin.x + gridTiles * gridTileSize, z), color);
			}
		}

		if (hovered && ImGui::IsMouseClicked(0) && IsDraggingAllowed())
		{
			ImVec2 mouse = ImGui::GetMousePos();
			m_nGridEditorStartTileX = (int)((mouse.x - origin.x) / m_fCellSize);
			m_nGridEditorStartTileZ = (int)((mouse.y - origin.y) / m_fCellSize);
			m_bGridEditorIsDragging = true;
		}	

		if (m_bGridEditorBrush && m_bGridEditorIsDragging && ImGui::IsMouseDown(0) && IsDraggingAllowed())
		{
			if (m_nGridEditorMode == GM_Tiles && !m_strSelectedTileTexture.empty())
			{
				ImVec2 mouse = ImGui::GetMousePos();
				int centerTileX = (int)((mouse.x - origin.x) / m_fCellSize);
				int centerTileZ = (int)((mouse.y - origin.y) / m_fCellSize);
				int half = m_nGridEditorBrushSize / 2;
				for (int tileZ = centerTileZ - half; tileZ < centerTileZ - half + m_nGridEditorBrushSize; tileZ++)
				{
					for (int tileX = centerTileX - half; tileX < centerTileX - half + m_nGridEditorBrushSize; tileX++)
					{
						if (tileX >= 0 && tileX < gridSize && tileZ >= 0 && tileZ < gridSize)
						{
							if (m_nGridEditorBrushShape == BM_Circle)
							{
								float dx = (float)(tileX - centerTileX);
								float dz = (float)(tileZ - centerTileZ);
								// only odd brushSizes produce circle looking circles
								if (!(m_nGridEditorBrushSize & 1))
								{ 
									dx += 0.5f;
									dz += 0.5f;
								} 
								float radius = m_nGridEditorBrushSize / 2.0f;
								if (dx * dx + dz * dz > radius * radius) continue;
							}
							if (tileX >= 0 && tileX < gridSize && tileZ >= 0 && tileZ < gridSize)
							{
								int ID = tileZ * gridSize + tileX;
								tiles.tiles[ID].tileName = m_strSelectedTileTexture;
								m_bGridEditorUpdateOnDrag = true;
							}
						}
					}
				}
			}
			if (m_bGridEditorUpdateOnDrag && m_bGridAlwaysUpdate)
			{
				RefreshMap();
				m_bGridEditorUpdateOnDrag = false;
			}
		}

		if (m_bGridEditorBrush && hovered && IsDraggingAllowed())
		{
			ImVec2 mouse = ImGui::GetMousePos();
			if (m_nGridEditorBrushShape == BM_Circle)
			{
				float radius = m_nGridEditorBrushSize / 2.0f * m_fCellSize;
				draw->AddCircle(mouse, radius, IM_COL32(255, 255, 255, 200), 32, 2.0f);
			}
			else 
			{
				float rectSize = m_fCellSize;

				int centerTileX = (int)((mouse.x - origin.x) / rectSize);
				int centerTileZ = (int)((mouse.y - origin.y) / rectSize);
				int half = m_nGridEditorBrushSize / 2;
				int minTileX = centerTileX - half;
				int minTileZ = centerTileZ - half;
				ImVec2 p0(origin.x + minTileX * rectSize, origin.y + minTileZ * rectSize);
				ImVec2 p1(p0.x + m_nGridEditorBrushSize * rectSize, p0.y + m_nGridEditorBrushSize * rectSize);
				draw->AddRect(p0, p1, IM_COL32(255, 255, 255, 200), 0, 0, 2.0f);

			}
		}

		if (!m_bGridEditorBrush && m_bGridEditorIsDragging && ImGui::IsMouseDown(0) && IsDraggingAllowed())
		{
			ImVec2 mouse = ImGui::GetMousePos();
			int curTileX = (int)((mouse.x - origin.x) / m_fCellSize);
			int curTileZ = (int)((mouse.y - origin.y) / m_fCellSize);
			int minTileX = min(m_nGridEditorStartTileX, curTileX);
			int maxTileX = max(m_nGridEditorStartTileX, curTileX);
			int minTileZ = min(m_nGridEditorStartTileZ, curTileZ);
			int maxTileZ = max(m_nGridEditorStartTileZ, curTileZ);

			if (minTileX < 0)
				minTileX = 0;
			if (maxTileX >= gridSize)
				maxTileX = gridSize - 1;

			if (minTileZ < 0)
				minTileZ = 0;
			if (maxTileZ >= gridSize)
				maxTileZ = gridSize - 1;

			ImVec2 p0(origin.x + minTileX * m_fCellSize, origin.y + minTileZ * m_fCellSize);
			ImVec2 p1(origin.x + (maxTileX + 1) * m_fCellSize, origin.y + (maxTileZ + 1) * m_fCellSize);
			draw->AddRectFilled(p0, p1, IM_COL32(0, 120, 255, 40));
			draw->AddRect(p0, p1, IM_COL32(0, 120, 255, 200));
		
		}


		if (m_bGridEditorIsDragging && ImGui::IsMouseReleased(0) && IsDraggingAllowed())
		{
			if (m_bGridEditorBrush) 
			{
				if (m_bGridEditorUpdateOnDrag && !m_bGridAlwaysUpdate) 
				{
					RefreshMap();
					m_bGridEditorUpdateOnDrag = false;
				}
			}
			else
			{
				ImVec2 mouse = ImGui::GetMousePos();
				int curTileX = (int)((mouse.x - origin.x) / m_fCellSize);
				int curTileZ = (int)((mouse.y - origin.y) / m_fCellSize);
				int minTileX = min(m_nGridEditorStartTileX, curTileX);
				int maxTileX = max(m_nGridEditorStartTileX, curTileX);
				int minTileZ = min(m_nGridEditorStartTileZ, curTileZ);
				int maxTileZ = max(m_nGridEditorStartTileZ, curTileZ);
				if (minTileX < 0)
					minTileX = 0;
				if (maxTileX >= gridSize)
					maxTileX = gridSize - 1;

				if (minTileZ < 0)
					minTileZ = 0;
				if (maxTileZ >= gridSize)
					maxTileZ = gridSize - 1;


				std::set<int> dragTiles;
				for (int tileZ = minTileZ; tileZ <= maxTileZ; tileZ++)
				{
					for (int tileX = minTileX; tileX <= maxTileX; tileX++)
						dragTiles.insert(tileZ * gridSize + tileX);
				}


				bool allSelected = true;
				for (int ID : dragTiles)
				{
					if (!m_selectedTiles.count(ID))
					{
						allSelected = false;
						break;
					}
				}

				if (ImGui::GetIO().KeyCtrl)
				{
					if (allSelected)
					{
						for (int ID : dragTiles)
							m_selectedTiles.erase(ID);
					}
					else
					{
						for (int ID : dragTiles)
							m_selectedTiles.insert(ID);
					}
				}
				else {
					if (allSelected && dragTiles == m_selectedTiles)
					{
						m_selectedTiles.clear();
					}
					else {
						m_selectedTiles = dragTiles;
					}
				}

				GenerateSelectionMesh();
			}
			m_bGridEditorIsDragging = false;
		}
	}
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::BeginChild("EditorBar", ImVec2(0, 0), false);
	{
		float panelH = ImGui::GetContentRegionAvail().y;

		ImGui::BeginChild("Grid Edit", ImVec2(0, panelH), true);
		{
			ImGui::SliderFloat("Zoom", &m_fCellSize, 4.0f, 64.0f);
			ImGui::SameLine();
			ImGui::Checkbox("Grid", &m_bGridEditorViewGrid);
			if (ImGui::BeginCombo("Mode", szCurrentGridMode))
			{
				for (int n = 0; n < IM_ARRAYSIZE(szGridModes); n++)
				{
					bool is_selected = (szCurrentGridMode == szGridModes[n]);
					if (ImGui::Selectable(szGridModes[n], is_selected))
						sprintf(szCurrentGridMode, szGridModes[n]);
					if (is_selected)
						ImGui::SetItemDefaultFocus();

				}
				ImGui::EndCombo();
			}

			m_nGridEditorMode = GetGridMode(szCurrentGridMode);

			if (m_nGridEditorMode == GM_Tiles)
			{
				DrawGridTab_EditControls();
				DrawGridTab_Tiles();
			}
			else if (m_nGridEditorMode == GM_Heightmap)
			{
				DrawGridTab_Heightmap();
			}
			else if (m_nGridEditorMode == GM_Colormap)
			{
				DrawGridTab_Colormap();
			}
			else if (m_nGridEditorMode == GM_Passmap || m_nGridEditorMode == GM_PassmapDesign)
			{
				DrawGridTab_Passmap();
			}
			else if (m_nGridEditorMode == GM_Watermap)
			{
				DrawGridTab_Watermap();
			}
		}
		ImGui::EndChild();

		
	}
	ImGui::EndChild();
}

void eMapViewer::DrawGridTab_EditControls()
{
	if (!IsDraggingAllowed())
		return;
	ImGui::Separator();
	if (ImGui::Checkbox("Brush", &m_bGridEditorBrush))
	{
		if (m_bGridEditorBrush)
		{
			m_selectedTiles.clear();
			DestroySelectionMesh();
		}

	}
	ImGui::SameLine();
	ImGui::RadioButton("Square", &m_nGridEditorBrushShape, BM_Square); ImGui::SameLine();
	ImGui::RadioButton("Circle", &m_nGridEditorBrushShape, BM_Circle);

	ImGui::Checkbox("Always Update", &m_bGridAlwaysUpdate);


	ImGui::SliderInt("Brush Size", &m_nGridEditorBrushSize, 1, 64);
	ImGui::Separator();
}

void eMapViewer::DrawGridTab_Tiles()
{
	TileMapInfo& tiles = map.GetTiles();
	if (ImGui::CollapsingHeader("Export"))
	{
		if (ImGui::Button("Save Tiles", { -FLT_MIN, 0 }))
		{
			SaveTileGrid();
		}
	}

	if (ImGui::CollapsingHeader("Edit Tiles"))
	{
		if (m_bGridEditorBrush)
		{
			std::string name(m_strSelectedTileTexture.begin(), m_strSelectedTileTexture.end());
			if (!m_strSelectedTileTexture.empty())
			{
				ImGui::Text("Selected Texture: %s", name.c_str());
			}
			else
			{
				ImGui::Text("Pick a texture from the list first to draw with it.", name.c_str());
			}
		}
		ImGui::BeginChild("##tileview", ImVec2(0, 0), true);
		{
			float thumbSize = 48.0f;
			float availW = ImGui::GetContentRegionAvail().x;
			float spacingX = ImGui::GetStyle().ItemSpacing.x;
			int cols = (int)((availW + spacingX) / (thumbSize + spacingX)) - 1;
			if (cols < 1)
				cols = 1;
			int col = 0;

			for (auto& pair : m_tileTextures)
			{
				if (!pair.second)
					continue;

				ImGui::PushID(pair.second);
				if (ImGui::ImageButton("##", (ImTextureID)pair.second, ImVec2(thumbSize, thumbSize)))
				{
					m_strSelectedTileTexture = pair.first;
					for (int ID : m_selectedTiles)
						tiles.tiles[ID].tileName = m_strSelectedTileTexture;

					RefreshMap();
				}

				if (ImGui::IsItemHovered())
				{
					std::string tipName(pair.first.begin(), pair.first.end());
					ImGui::SetTooltip("%s", tipName.c_str());
				}

				ImGui::PopID();

				col++;
				if (col < cols)
					ImGui::SameLine();
				else
					col = 0;
			}
		}
		ImGui::EndChild();
	}
}

void eMapViewer::DrawGridTab_Heightmap()
{
	if (ImGui::CollapsingHeader("Export"))
	{
		if (ImGui::Button("Save as 16 Bit Grayscale PNG", { -FLT_MIN, 0 }))
		{
			SaveMapToImage(IEM_Heightmap);
		}
		if (ImGui::Button("Save Displace.bin", { -FLT_MIN, 0 }))
		{
			SaveHeightmap();
		}
	}
	if (ImGui::CollapsingHeader("Import"))
	{
		static float min;
		static float max;

		ImGui::TextWrapped("These values control scaling amount of the heightmap image.");
		ImGui::SliderFloat("Min. Height", &min, 0.0, MAP_MAXIMUM_HEIGHT);
		ImGui::SliderFloat("Max. Height", &max, 0.0, MAP_MAXIMUM_HEIGHT);
		if (ImGui::Button("Import 16 Bit Grayscale PNG", { -FLT_MIN, 0 }))
		{
			LoadHeightmap(min, max);
		}
	}
}

void eMapViewer::DrawGridTab_Colormap()
{
	if (ImGui::CollapsingHeader("Export"))
	{
		if (ImGui::Button("Save as 24 bit BMP", { -FLT_MIN, 0 }))
		{
			SaveMapToImage(IEM_Colormap);
		}
	}
	if (ImGui::CollapsingHeader("Import"))
	{
		if (ImGui::Button("Import 24 bit BMP", { -FLT_MIN, 0 }))
		{
			LoadImageToMap(IEM_Colormap);
		}
	}
}

void eMapViewer::DrawGridTab_Passmap()
{
	ImGui::Separator();
	ImGui::Checkbox("View In Color", &m_bGridViewPassmapColor);
	ImGui::Separator();

	if (ImGui::CollapsingHeader("Export"))
	{
		if (ImGui::Button("Save as 24 bit BMP", { -FLT_MIN, 0 }))
		{
			SaveMapToImage(m_nGridEditorMode == GM_Passmap ? IEM_Passmap : IEM_PassmapDesign);
		}
	}
	if (ImGui::CollapsingHeader("Import"))
	{
		if (ImGui::Button("Import 24 bit BMP", { -FLT_MIN, 0 }))
		{
			LoadImageToMap(m_nGridEditorMode == GM_Passmap ? IEM_Passmap : IEM_PassmapDesign);
		}
	}
	if (m_nGridEditorMode == GM_Passmap)
	{
		if (ImGui::CollapsingHeader("Generate (Experimental)"))
		{
			ImGui::Checkbox("Cover Map Borders", &m_bPassMapGenerateBorders);
			ImGui::SliderFloat("Slope Threshold", &m_fPassmapSlopeThreshold, 1.0f, 100.0f);
			ImGui::SliderFloat("Edge Roughness", &m_fPassMapSmoothing, 0.0, 1.0f);
			ImGui::SliderFloat("Block Past Height", &m_fPassMapBlockHeight, MAP_BASELINE, MAP_MAXIMUM_HEIGHT);
			ImGui::SliderInt("Minimum Value", &m_nPassMapMinimumAcceptableValue, 0, 255);
			ImGui::Separator();
			if (ImGui::Button("Generate", { -FLT_MIN, 0 }))
				GeneratePassMap();
		}
	}

}

void eMapViewer::DrawGridTab_Watermap()
{
	static float waterLevel = 100.0f;
	static bool flag = false;
	ImGui::Separator();
	ImGui::SliderFloat("Level", &waterLevel, 0.0f, MAP_MAXIMUM_HEIGHT);
	ImGui::Checkbox("Flag", &flag);
	if (ImGui::Button("Set", { -FLT_MIN, 0 }))
	{
		for (int ID : m_selectedTiles)
		{
			map.SetWaterMapFlag(ID, flag);
			map.SetWaterMapPoint(ID, waterLevel);
		}
	}

}

void eMapViewer::DrawWorldTab()
{
	
}

void eMapViewer::DrawCameraTab()
{
	ImGui::TextWrapped("Camera Position");
	ImGui::Separator();
	ImGui::InputFloat3("X | Y | Z", &TheCamera.pos. X);
	ImGui::TextWrapped("Camera Rotation");
	ImGui::Separator();
	ImGui::InputFloat2("X | Y", &TheCamera.rot.X);
	ImGui::Separator();
	ImGui::InputFloat("Camera Speed", &TheCamera.camSpeed);
	ImGui::InputFloat("Camera Rotation Speed", &TheCamera.camRotSpeed);
}

void eMapViewer::DrawWorldNodeNames()
{
	ImDrawList* draw = ImGui::GetBackgroundDrawList();

	for (auto& WorldNode : map.m_vecWorldNodes)
	{
		Vector rootDrawPos = {};
		GetNodeDrawPos(&WorldNode.root, nullptr, rootDrawPos);
		Vector rootScreen = {};
		WorldToScreen(&rootDrawPos, &rootScreen);

		if (m_bDrawWorldNodeNames)
			DrawWorldNodeName(&WorldNode.root, nullptr, 0);

		for (unsigned int i = 0; i < WorldNode.nodes.size(); i++)
		{
			WorldNodeInfo& child = WorldNode.nodes[i];
			Vector childDrawPos = {};
			GetNodeDrawPos(&child, &WorldNode.root, childDrawPos);
			Vector childScreen = {};
			WorldToScreen(&childDrawPos, &childScreen);

			DWORD nodeColor = WorldNode_GetNodeColor(child.nodeClass);
			int r = (nodeColor >> 16) & 0xFF;
			int g = (nodeColor >> 8) & 0xFF;
			int b = nodeColor & 0xFF;


			if (m_bDrawWorldNodes && !(childScreen.Z <= 0.0f || childScreen.Z >= 1.0f) && !(rootScreen.Z <= 0.0f || rootScreen.Z >= 1.0f))
				draw->AddLine(ImVec2(rootScreen.X, rootScreen.Y),ImVec2(childScreen.X, childScreen.Y),IM_COL32(r,g,b, 255), 1.0f);

			if (m_bDrawWorldNodeNames)
				DrawWorldNodeName(&child, &WorldNode.root, i);
		}
	}
}

void eMapViewer::DrawWorldNodeName(WorldNodeInfo* node, WorldNodeInfo* root, int index)
{
	Vector drawPos = {};
	GetNodeDrawPos(node, root, drawPos);

	if (root)
		index += 1;

	float scale = 1.0f;
	if (root)
		scale = 0.85f;

	float fontSize = ImGui::GetFontSize() * scale;

	Vector textPos = {};
	WorldToScreen(&drawPos, &textPos);

	if (textPos.Z > 0.0f && textPos.Z < 1.0f)
	{

		ImDrawList* draw = ImGui::GetBackgroundDrawList();

		std::wstring idStr = node->name;
		std::string id(idStr.begin(), idStr.end());
		std::string shortName = WorldNode_GetShortClassName(node->nodeClass) + " (" + id + ")";


		ImVec2 textSize = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0.0, shortName.c_str());
		float lineHeight = ImGui::GetTextLineHeight();

		float pad = 2.0f;
		float yOffset = index * (lineHeight + pad + 1.0f);
		yOffset = 0.0f;

		ImVec2 text2DPos(textPos.X, textPos.Y + yOffset);

		ImVec2 bgMin(text2DPos.x - pad, text2DPos.y - pad);
		ImVec2 bgMax(text2DPos.x + textSize.x + pad, text2DPos.y + textSize.y + pad);


		draw->AddRectFilled(bgMin, bgMax, IM_COL32(0, 0, 0, 200), 2.0f);
		draw->AddText(ImGui::GetFont(), fontSize, text2DPos, IM_COL32(255, 255, 255, 255), shortName.c_str());
	}
}

void eMapViewer::DrawWorldNodeList()
{   
	if (!m_bMapLoaded)
		return;

	if (!m_bWorldNodeList)
		return;

	ImGui::Begin("World Node List", &m_bWorldNodeList);
	{
		static ImGuiTextFilter     Filter;
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::SetNextItemShortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_Tooltip);
		ImGui::PushItemFlag(ImGuiItemFlags_NoNavDefaultFocus, true);
		if (ImGui::InputTextWithHint("##Filter", "Search", Filter.InputBuf, IM_COUNTOF(Filter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll))
			Filter.Build();
		ImGui::PopItemFlag();
		if (ImGui::BeginChild("##tree", ImVec2(300, 0), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened))
		{
			if (ImGui::BeginTable("##bg", 1, ImGuiTableFlags_RowBg))
			{
				for (unsigned int i = 0; i < map.m_vecWorldNodes.size(); i++)
				{
					WorldNode* node = &map.m_vecWorldNodes[i];

					if (Filter.PassFilter(node->root.GetPrettyName().c_str())) // Filter root node
						DrawWorldNode(&node->root, &node->nodes);
				}

				ImGui::EndTable();
			}
		}
		ImGui::EndChild();
		ImGui::SameLine();
		ImGui::BeginChild("##nodeinfo", { 0, -ImGui::GetFrameHeightWithSpacing() });
		{
			if (WorldNodeInfo* node = VisibleNode)
			{
				static char nodeBuff[256];
				ImGui::Text("%s", node->GetName().c_str());
				ImGui::Separator();

				ImGui::LabelText(node->GetClass().c_str(), "Class");
				ImGui::LabelText(node->GetName().c_str(), "Name");
				ImGui::LabelText(node->GetID().c_str(), "ID");
				sprintf(nodeBuff, "%d", node->orgRel);
				ImGui::LabelText(nodeBuff, "OrgRel");
				sprintf(nodeBuff, "%.2f %.2f %.2f", node->org.X, node->org.Y, node->org.Z);
				ImGui::LabelText(nodeBuff, "Position");
				sprintf(nodeBuff, "%.2f %.2f %.2f %.2f", node->rot.X, node->rot.Y, node->rot.Z, node->rot.W);
				ImGui::LabelText(nodeBuff, "Rotation");
				sprintf(nodeBuff, "%.2f %.2f %.2f", node->scale.X, node->scale.Y, node->scale.Z);
				ImGui::LabelText(nodeBuff, "Scale");
				if (ImGui::Button("Focus Camera", { -FLT_MIN, 0 }))
				{
					Vector focusPos;
					focusPos.X = node->org.X;
					focusPos.Z = node->org.Y;
					focusPos.Y = GetHeightmapPoint(focusPos.X, focusPos.Z);
					focusPos.Y += node->org.Z;
					FocusCameraAtPoint(focusPos);
				}
			}
		}
		ImGui::EndChild();
	}
	ImGui::End();
}

void eMapViewer::DrawWorldNode(WorldNodeInfo* node, std::vector<WorldNodeInfo>* children)
{
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::PushID(node->GetName().c_str());
	ImGuiTreeNodeFlags tree_flags = ImGuiTreeNodeFlags_None;
	tree_flags |= ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;// Standard opening mode as we are likely to want to add selection afterwards
	tree_flags |= ImGuiTreeNodeFlags_NavLeftJumpsToParent;  // Left arrow support
	tree_flags |= ImGuiTreeNodeFlags_SpanFullWidth;         // Span full width for easier mouse reach
	tree_flags |= ImGuiTreeNodeFlags_DrawLinesToNodes;      // Always draw hierarchy outlines
	if (node == VisibleNode)
		tree_flags |= ImGuiTreeNodeFlags_Selected;

	bool has_children = children && !children->empty();
	if (!has_children)
		tree_flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_Bullet;

	bool node_open = ImGui::TreeNodeEx("", tree_flags, "%s", node->GetPrettyName().c_str());

	if (ImGui::IsItemFocused())
		VisibleNode = node;
	if (node_open)
	{
		if (has_children)
		{
			for (auto& child : *children)
				DrawWorldNode(&child, nullptr);
		}
		ImGui::TreePop();
	}
	ImGui::PopID();
}

void eMapViewer::DrawWorldObjectList()
{
	if (!m_bMapLoaded)
		return;
	if (!m_bWorldObjectList)
		return;

	ImGui::Begin("World Object List", &m_bWorldObjectList);
	{
		static ImGuiTextFilter Filter;
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::SetNextItemShortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_Tooltip);
		ImGui::PushItemFlag(ImGuiItemFlags_NoNavDefaultFocus, true);
		if (ImGui::InputTextWithHint("##Filter", "Search", Filter.InputBuf, IM_COUNTOF(Filter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll))
			Filter.Build();
		ImGui::PopItemFlag();

		if (ImGui::BeginChild("##tree", ImVec2(300, 0), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened))
		{
			if (ImGui::BeginTable("##bg", 1, ImGuiTableFlags_RowBg))
			{
				for (unsigned int i = 0; i < map.m_vecWorldObjects.size(); i++)
				{
					WorldObject* obj = &map.m_vecWorldObjects[i];
					std::string name(obj->root.base.name.begin(), obj->root.base.name.end());
					if (Filter.PassFilter(name.c_str()))
						DrawWorldObjectNode(obj);
				}
				ImGui::EndTable();
			}
		}
		ImGui::EndChild();

		ImGui::SameLine();

		ImGui::BeginChild("##objinfo", { 0, -ImGui::GetFrameHeightWithSpacing() });
		{
			if (m_pVisibleObject)
				DrawWorldObjectProperties(&m_pVisibleObject->root);
		}
		ImGui::EndChild();
	}
	ImGui::End();
}

void eMapViewer::DrawWorldObjectNode(WorldObject* obj)
{
	ImGui::TableNextRow();
	ImGui::TableNextColumn();

	std::string name(obj->root.base.name.begin(), obj->root.base.name.end());
	std::string className(obj->root.className.begin(), obj->root.className.end());
	std::string label = name + " (" + className + ")";

	ImGui::PushID(name.c_str());

	ImGuiTreeNodeFlags tree_flags = ImGuiTreeNodeFlags_None;
	tree_flags |= ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;// Standard opening mode as we are likely to want to add selection afterwards
	tree_flags |= ImGuiTreeNodeFlags_NavLeftJumpsToParent;  // Left arrow support
	tree_flags |= ImGuiTreeNodeFlags_SpanFullWidth;         // Span full width for easier mouse reach
	tree_flags |= ImGuiTreeNodeFlags_DrawLinesToNodes;      // Always draw hierarchy outlines

	if (m_pVisibleObject == obj)
		tree_flags |= ImGuiTreeNodeFlags_Selected;

	bool has_children = !obj->children.empty();
	if (!has_children)
		tree_flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_Bullet;

	bool node_open = ImGui::TreeNodeEx("", tree_flags, "%s", label.c_str());

	if (ImGui::IsItemFocused())
		m_pVisibleObject = obj;

	if (node_open)
	{
		if (has_children)
		{
			for (auto& child : obj->children)
				DrawWorldObjectNode(&child);
		}
		ImGui::TreePop();
	}

	ImGui::PopID();
}

void eMapViewer::DrawWorldObjectProperties(WorldObjectInfo* info)
{
	if (!info)
		return;

	static char buff[256];
	std::string name(info->base.name.begin(), info->base.name.end());
	std::string className(info->className.begin(), info->className.end());
	std::string modelName(info->base.ModelName.begin(), info->base.ModelName.end());

	ImGui::Text("%s", name.c_str());
	ImGui::Separator();

	ImGui::LabelText(className.c_str(), "Class");
	ImGui::LabelText(name.c_str(), "Name");
	if (!modelName.empty())
		ImGui::LabelText(modelName.c_str(), "Model");
	sprintf(buff, "%d", info->base.Belong);
	ImGui::LabelText(buff, "Belong");
	sprintf(buff, "%.2f %.2f %.2f", info->base.pos.X, info->base.pos.Y, info->base.pos.Z);
	ImGui::LabelText(buff, "Position");
	sprintf(buff, "%.2f", info->base.angle);
	ImGui::LabelText(buff, "Angle");

	if (!info->base.Repository.empty())
	{
		std::string repo(info->base.Repository.begin(), info->base.Repository.end());
		ImGui::LabelText(repo.c_str(), "Repository");
	}

	switch (info->objectClass)
	{
	case OC_Player:
		if (ImGui::CollapsingHeader("Player"))
		{
			sprintf(buff, "%.0f", info->player.curExp);
			ImGui::LabelText(buff, "Experience");
			sprintf(buff, "%.0f", info->player.curScore);
			ImGui::LabelText(buff, "Score");
			sprintf(buff, "%.0f / %.0f", info->player.mana, info->player.maxMana);
			ImGui::LabelText(buff, "Mana");
			sprintf(buff, "%.1f", info->player.mpr);
			ImGui::LabelText(buff, "Mana Regen");
			sprintf(buff, "%d", info->player.gold);
			ImGui::LabelText(buff, "Gold");
			sprintf(buff, "%d", info->player.lp);
			ImGui::LabelText(buff, "LP");
			sprintf(buff, "%.1f", info->player.magicSkill);
			ImGui::LabelText(buff, "Magic Skill");
			sprintf(buff, "%d", info->player.lairMastery);
			ImGui::LabelText(buff, "Lair Mastery");
			sprintf(buff, "%.1f%%", info->player.troopDiscount);
			ImGui::LabelText(buff, "Troop Discount");
			sprintf(buff, "%.1f%%", info->player.unitDiscount);
			ImGui::LabelText(buff, "Unit Discount");
		}
		break;
	case OC_Town:
		if (ImGui::CollapsingHeader("Town"))
		{
			sprintf(buff, "%d", info->town.curLevel);
			ImGui::LabelText(buff, "Current Level");

			for (int i = 0; i < (int)info->town.levels.size(); i++)
			{
				auto& lvl = info->town.levels[i];
				std::string lvlName(lvl.name.begin(), lvl.name.end());
				sprintf(buff, "Level %d: %s", i, lvlName.c_str());
				if (ImGui::TreeNode(buff))
				{
					if (!lvl.guards.empty())
					{
						std::string s(lvl.guards.begin(), lvl.guards.end());
						ImGui::LabelText(s.c_str(), "Guards");
					}
					if (!lvl.production.empty())
					{
						std::string s(lvl.production.begin(), lvl.production.end());
						ImGui::LabelText(s.c_str(), "Production");
					}
					ImGui::TreePop();
				}
			}
		}
		break;
	case OC_Lair:
		if (ImGui::CollapsingHeader("Lair"))
		{
			if (!info->lair.population.empty())
			{
				std::string s(info->lair.population.begin(), info->lair.population.end());
				ImGui::LabelText(s.c_str(), "Population");
			}
			if (!info->lair.guards.empty())
			{
				std::string s(info->lair.guards.begin(), info->lair.guards.end());
				ImGui::LabelText(s.c_str(), "Guards");
			}
			if (!info->lair.fighters.empty())
			{
				std::string s(info->lair.fighters.begin(), info->lair.fighters.end());
				ImGui::LabelText(s.c_str(), "Fighters");
			}
			if (!info->lair.magicList.empty())
			{
				std::string s(info->lair.magicList.begin(), info->lair.magicList.end());
				ImGui::LabelText(s.c_str(), "Magic");
			}
			sprintf(buff, "%.1f", info->lair.reproductTimeout);
			ImGui::LabelText(buff, "Reprod. Timeout");
			sprintf(buff, "%.1f", info->lair.aggressiveness);
			ImGui::LabelText(buff, "Aggressiveness");
		}
		break;
	case OC_Location:
		if (ImGui::CollapsingHeader("Location"))
		{
			sprintf(buff, "%.1f", info->location.radius);
			ImGui::LabelText(buff, "Radius");
			if (!info->location.targetClasses.empty())
			{
				std::string s(info->location.targetClasses.begin(), info->location.targetClasses.end());
				ImGui::LabelText(s.c_str(), "Target Classes");
			}
			if (!info->location.tolerance.empty())
			{
				std::string s(info->location.tolerance.begin(), info->location.tolerance.end());
				ImGui::LabelText(s.c_str(), "Tolerance");
			}
		}
		break;
	case OC_Chest:
		if (ImGui::CollapsingHeader("Chest"))
		{
			sprintf(buff, "%d", info->chest.amount);
			ImGui::LabelText(buff, "Amount");
		}
		break;

	case OC_Troop:
		if (ImGui::CollapsingHeader("Troop"))
		{
			sprintf(buff, "%d", info->troop.promoLevel);
			ImGui::LabelText(buff, "Promo Level");
		}
		break;

	case OC_Unit:
		if (ImGui::CollapsingHeader("Unit"))
		{
			auto it = map.m_gameObjectMap.find(info->base.ModelName);
			if (it != map.m_gameObjectMap.end() && it->second.className == L"Unit")
			{
				UnitProperties& u = it->second.unitProps;
				sprintf(buff, "%.0f", u.maxhp);
				ImGui::LabelText(buff, "Max HP");
				sprintf(buff, "%.1f", u.attack);
				ImGui::LabelText(buff, "Attack");
				sprintf(buff, "%.1f", u.attackDelay);
				ImGui::LabelText(buff, "Attack Delay");
				sprintf(buff, "%.1f", u.attackRadius);
				ImGui::LabelText(buff, "Attack Radius");
				sprintf(buff, "%.0f %.0f %.0f", u.meleeDamage.X, u.meleeDamage.Y, u.meleeDamage.Z);
				ImGui::LabelText(buff, "Melee Damage");
				sprintf(buff, "%.0f %.0f %.0f", u.armor.X, u.armor.Y, u.armor.Z);
				ImGui::LabelText(buff, "Armor");
				sprintf(buff, "%.0f %.0f %.0f", u.resist.X, u.resist.Y, u.resist.Z);
				ImGui::LabelText(buff, "Resist");
				sprintf(buff, "%.1f", u.walkSpeed);
				ImGui::LabelText(buff, "Walk Speed");
				sprintf(buff, "%.1f", u.runSpeed);
				ImGui::LabelText(buff, "Run Speed");
				sprintf(buff, "%.1f", u.fov);
				ImGui::LabelText(buff, "FOV");
				sprintf(buff, "%.1f", u.shotDist);
				ImGui::LabelText(buff, "Shot Dist");
				sprintf(buff, "%.1f%%", u.criticalHit);
				ImGui::LabelText(buff, "Critical Hit");
				sprintf(buff, "%.1f", u.hpr);
				ImGui::LabelText(buff, "HP Regen");

				std::string group(it->second.group.begin(), it->second.group.end());
				std::string prof(it->second.profession.begin(), it->second.profession.end());
				if (!group.empty())
					ImGui::LabelText(group.c_str(), "Group");
				if (!prof.empty())
					ImGui::LabelText(prof.c_str(), "Profession");
			}
		}
		break;
	case OC_ArmyGenerator:
		if (ImGui::CollapsingHeader("Army Generator"))
		{
			if (!info->armyGen.army.empty())
			{
				std::string s(info->armyGen.army.begin(), info->armyGen.army.end());
				ImGui::LabelText(s.c_str(), "Army");
			}
			if (!info->armyGen.cargo.empty())
			{
				std::string s(info->armyGen.cargo.begin(), info->armyGen.cargo.end());
				ImGui::LabelText(s.c_str(), "Cargo");
			}
			sprintf(buff, "%d", info->armyGen.amount);
			ImGui::LabelText(buff, "Amount");
			sprintf(buff, "%.1f", info->armyGen.everyGameMinute);
			ImGui::LabelText(buff, "Every (min)");
			if (!info->armyGen.commands.empty())
			{
				std::string s(info->armyGen.commands.begin(), info->armyGen.commands.end());
				ImGui::LabelText(s.c_str(), "Commands");
			}
		}
		break;
	default:
		break;
	}

	if (info->base.pos.X != 0.0f || info->base.pos.Y != 0.0f)
	{
		if (ImGui::Button("Focus Camera", { -FLT_MIN, 0 }))
		{
			Vector focusPos;
			focusPos.X = info->base.pos.X;
			focusPos.Z = info->base.pos.Y;
			focusPos.Y = GetHeightmapPoint(focusPos.X, focusPos.Z);
			focusPos.Y += info->base.pos.Z;
			FocusCameraAtPoint(focusPos);
		}
	}
}

void eMapViewer::DrawGameObjectTree(GameObjectFolder& folder)
{
	for (auto& sub : folder.subfolders)
	{
		if (ImGui::TreeNode(std::string(sub.name.begin(), sub.name.end()).c_str()))
		{
			DrawGameObjectTree(sub);
			ImGui::TreePop();
		}
	}

	for (auto& entry : folder.models)
	{
		std::string name(entry.modelName.begin(), entry.modelName.end());
		if (ImGui::Selectable(name.c_str(), m_selectedGameObject == entry.modelName))
		{
			m_selectedGameObject = entry.modelName;
		}
	}
}

bool eMapViewer::IsDraggingAllowed()
{
	return true;
	//return m_nGridEditorMode == GM_Tiles || m_nGridEditorMode == GM_Heightmap || m_nGridEditorMode == GM_Watermap;
}

void eMapViewer::RefreshMap()
{
	GenerateHeightMapMesh();

	if (m_bDrawFakeBlending)
		GenerateFakeBlending();

	CreateColorMap();
}

float eMapViewer::CalculateLight(int x, int z, int mapSize)
{
	int xm = (x > 0) ? x - 1 : 0;
	int xp = (x < mapSize - 1) ? x + 1 : mapSize - 1;
	int zm = (z > 0) ? z - 1 : 0;
	int zp = (z < mapSize - 1) ? z + 1 : mapSize - 1;

	float hL = map.GetHeightMapPoint(z * mapSize + xm);
	float hR = map.GetHeightMapPoint(z * mapSize + xp);
	float hD = map.GetHeightMapPoint(zm * mapSize + x);
	float hU = map.GetHeightMapPoint(zp * mapSize + x);

	float nx = hL - hR;
	float nz = hD - hU;
	float ny = 50.0f; // light value for calculated normals

	float len = sqrtf(nx * nx + ny * ny + nz * nz);

	if (len > 0.0f) 
	{ 
		nx /= len; 
		ny /= len; 
		nz /= len; 
	}

	Vector sunPosCopy = sunPos;

	len = sunPosCopy.Magnitude();
	sunPosCopy /= len;

	float dot = nx * sunPosCopy.X + ny * sunPosCopy.Y + nz * sunPosCopy.Z;

	if (dot < 0.15f)
		dot = 0.15f; 
	if (dot > 1.0f) 
		dot = 1.0f;

	return dot;
}

void eMapViewer::SetDefaultMapCameraView()
{
	Vector defaultView = map.GetDefaultCamView();
	Vector defaultRot = map.GetDefaultCamRot();


	TheCamera.pos.X = defaultView.X;
	TheCamera.pos.Y = defaultView.Z;
	TheCamera.pos.Z = defaultView.Y;


	TheCamera.rot = defaultRot;
}

void eMapViewer::GetNodeDrawPos(WorldNodeInfo* node, WorldNodeInfo* root, Vector& drawPos)
{
	if (root)
	{
		float orgRotZ = root->rot.Z;
		float orgRotW = root->rot.W;
		float angle = 2.0f * atan2f(orgRotZ, orgRotW);

		float cos = cosf(angle);
		float sin = sinf(angle);
		float x = node->org.X;
		float z = node->org.Y;

		float rotX = x * cos - z * sin;
		float rotZ = x * sin + z * cos;

		drawPos.X = root->org.X + rotX;
		drawPos.Z = root->org.Y + rotZ;

		if (root->orgRel)
		{
			drawPos.Y = GetHeightmapPoint(drawPos.X, drawPos.Z);
			drawPos.Y += root->org.Z + node->org.Z;
		}
		else
			drawPos.Y = root->org.Z + node->org.Z;
	}
	else
	{
		drawPos.X = node->org.X;
		drawPos.Z = node->org.Y;
		if (node->orgRel)
		{
			drawPos.Y = GetHeightmapPoint(drawPos.X, drawPos.Z);
			drawPos.Y += node->org.Z;
		}
		else
			drawPos.Y = node->org.Z;
	}

}

bool eMapViewer::ImGuiWantsMouse()
{
	if (!m_bImGuiInit)
		return false;

	return ImGui::GetIO().WantCaptureMouse;
}

std::wstring SetPathFromButton(const wchar_t* filter, const wchar_t* ext, HWND hWnd)
{
	wchar_t szBuffer[MAX_PATH] = {};
	OPENFILENAME ofn = {};

	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hWnd;
	ofn.lpstrFilter = filter;
	ofn.lpstrFile = szBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
	ofn.lpstrDefExt = ext;
	std::wstring out;
	if (GetOpenFileName(&ofn))
		out = szBuffer;

	return out;
}

std::wstring SetSavePathFromButton(const wchar_t* filter, const wchar_t* ext, HWND hWnd)
{
	wchar_t szBuffer[MAX_PATH] = {};
	OPENFILENAME ofn = {};

	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hWnd;
	ofn.lpstrFilter = filter;
	ofn.lpstrFile = szBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT;
	ofn.lpstrDefExt = ext;
	std::wstring out;
	if (GetSaveFileName(&ofn))
		out = szBuffer;

	return out;
}
