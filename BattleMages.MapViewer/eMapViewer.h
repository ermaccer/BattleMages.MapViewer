#pragma once
#include <string>
#include <d3d9.h>
#include "Windows.h"
#include <DirectXMath.h>
#include "imgui/imgui.h"
#include "Vector.h"
#include <vector>
#include <map>
#include <set>
#include "eMapLoader.h"
#include "eModelLoader.h"
#include "eGameObjects.h"

using namespace DirectX;

#define D3DFVF_MAPVERT (D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX2)
#define D3DFVF_VERT (D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1)

struct MapVertex {
	float x, y, z;
	DWORD diffuse;
	float u, v;
	float colorU, colorV;
};

struct Vertex {
	float x, y, z;
	DWORD diffuse;
	float u, v;
};




struct MapTileBounds { 
	int x0;
	int z0;
	int x1;
	int z1;
};

enum GridMode {
	GM_Tiles,
	GM_Heightmap,
	GM_Colormap,
	GM_Passmap,
	GM_PassmapDesign,
	GM_Watermap,
	GM_Total,
};


enum BrushMode {
	BM_Square,
	BM_Circle,
	BM_Max,
};

enum HeightmapBrushMode {
	HBM_Raise,
	HBM_Lower,
	HBM_Flat,
	HBM_Texture,
	HBM_Passmap,
	HBM_PassmapDesign
};

enum ImageExportMode {
	IEM_Heightmap,
	IEM_Colormap,
	IEM_Passmap,
	IEM_PassmapDesign,
};

enum SnapshotMode {
	SM_Passmap,
	SM_Default,
	SM_Minimap,
	SM_MinimapPlus,
};

enum MouseMode {
	MM_None,
	MM_Brush,
	MM_Select
};

struct Camera {
	Vector rot;
	Vector pos;

	bool mouseLeft;
	bool mouseRight;
	bool mouseMiddle;
	
	int mouseX;
	int mouseY;

	float camSpeed;
	float camRotSpeed;
};

// each texture is a seperate mesh + store tile IDs per texture
// for faster editing
struct TileMesh {
	IDirect3DVertexBuffer9* verts = nullptr;
	int numVerts;
	std::wstring texName;
	std::vector<int> cellIDs; 
};

struct MapFakeBlendingStrip {
	IDirect3DVertexBuffer9* verts = nullptr;
	int numVerts = 0;
	std::wstring texName;
	IDirect3DTexture9* maskTexture = nullptr;
};

class eMapViewer {
private:
	HWND m_hWnd = 0;
	int m_nResX = 1024;
	int m_nResY = 768;
	std::wstring m_strCurWorkingFolder = {};


	// d3d9
	IDirect3D9* m_d3d9 = nullptr;
	IDirect3DDevice9* m_device = nullptr;

	IDirect3DVertexBuffer9* m_tileGridMesh = nullptr;
	int m_tileGridMeshNumVertexes = 0;

	IDirect3DVertexBuffer9* m_selectionMesh = nullptr;
	int m_selectionMeshNumVertexes = 0;

	IDirect3DVertexBuffer9* m_passMapMesh = nullptr;
	int m_passMapMeshNumVertexes = 0;

	IDirect3DVertexBuffer9* m_passMapDesignMesh = nullptr;
	int m_passMapDesignMeshNumVertexes = 0;

	XMMATRIX m_projectionMatrix = {};
	XMMATRIX m_viewMatrix = {};
	D3DPRESENT_PARAMETERS m_presentationParams = {};
	bool m_bDeviceLost = false;
	bool m_bImGuiInit = false;
	bool m_bFontReload = false;

	int g_ResizeWidth = 0;
	int g_ResizeHeight = 0;

	std::map<std::wstring, IDirect3DTexture9*> m_tileTextures;
	std::set<int> m_selectedTiles;
	float m_fFakeBlendingOverlaySize = 0.5f;
	int m_nFakeBlendingTexSize = 256;
	std::vector<MapFakeBlendingStrip> m_fakeBlendStrips;
	IDirect3DTexture9* m_pColorMapTexture = nullptr;
	IDirect3DTexture9* m_pCircleMask = nullptr;

	std::vector<TileMesh> m_heightMapMesh;

	// editor
	bool	m_bMapLoaded = false;
	float	m_fToolbarHeight = 0.0f;
	float	m_fMaxBrushStrength = 100.0f;


	bool	m_bDrawGrid = false;
	bool	m_bDrawShading = true;
	bool	m_bDrawColorMap = false;
	bool	m_bDrawPassMap = false;
	bool	m_bDrawFakeBlending = false;
	bool	m_bDrawPassMapDesign = false;
	bool	m_bDrawWatermap = true;
	bool	m_bDrawWorldNodes = false;
	bool	m_bDrawWorldObjects = true;
	bool	m_bDrawStaticModels = true;
	bool	m_bDrawWorldNodeNames = false;

	bool	m_bMapInfo = true;
	bool	m_bGridEditor = false;
	bool	m_bWorldNodeList = false;
	bool	m_bWorldObjectList = false;
	bool	m_bSidebar = true;

	int		m_nMouseMode = MM_None;
	int		m_nBrushMode = HBM_Raise;
	float	m_fBrushSize = 1;
	bool	m_bBrushIsCircle = true;


	float	m_nBrushHitX = 0;
	float	m_nBrushHitZ = 0;
	bool	m_bBrushHit = false;
	float	m_fBrushStrength = 25.0f;

	int		m_nPassWeightIndex = 0;

	std::set<int> m_brushTiles;


	bool	m_bGridEditorIsDragging = false;
	int		m_nGridEditorStartTileX = -1;
	int		m_nGridEditorStartTileZ = -1;
	bool	m_bGridEditorUpdateOnDrag = false;
	bool	m_bGridEditorBrush = false;
	bool	m_bGridAlwaysUpdate = true;
	int		m_nGridEditorBrushSize = 1;
	int		m_nGridEditorBrushShape = BM_Square;
	int		m_nGridEditorMode = 0;
	bool	m_bGridViewPassmapColor = false;
	bool	m_bGridEditorViewGrid = true;

	char	szCurrentGridMode[128];
	char	szStatusText[1024];

	float	 m_fHeightMapMin = MAP_BASELINE;
	float	 m_fHeightMapMax = MAP_MAXIMUM_HEIGHT;

	int m_nSnapshotMode = SM_Passmap;
	float m_fCellSize = 8.0f;
	

	std::wstring m_strSelectedTileTexture;
	std::wstring m_selectedGameObject;

	// passmap generator
	float	 m_fPassmapSlopeThreshold = 5.0f;
	// default for most maps, bm1 seems to be more lenient with this
	int		 m_nPassMapMinimumAcceptableValue = 128;
	bool	 m_bPassMapGenerateBorders = true;
	float	 m_fPassMapBlockHeight = 2500.0f;
	float	 m_fPassMapSmoothing = 0.5f;


	WorldNodeInfo* VisibleNode = NULL;
	WorldObject* m_pVisibleObject = NULL;
public:
	bool m_bIsFocused = true;

	Vector sunPos = { 0.5f, 1.0f, 0.5f };
	Camera TheCamera;


	eMapViewer();

	IDirect3DDevice9* GetDevice();

	void SetWorkingFolder(std::wstring path);
	void SwitchToWorkingFolder();

	void SetStatusText(const char* fmt, ...);
	
	static LRESULT WINAPI WndProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
	void Start(HINSTANCE hInstance, int nCmdShow);
	void Start3D();
	void StartImGui();
	void ImGui_SetStyle();
	void ImGui_ReloadFont();
	float GetDeltaTime();

	void WorldToScreen(Vector* in, Vector* out);
	void FocusCameraAtPoint(Vector point);

	void Process();
	void ProcessImGui();
	void Render3D();
	void RenderMap();
	void RenderImGui();
	void ResetDevice();
	void Stop();
	void SetupMatrix();
	void ProcessCamera();

	void ProcessViewerMouse();
	void ProcessMouseSelect();
	void ProcessMouseBrush();
	void ProcessMouseClick_Mapping(bool passmap);
	void ProcessMouseClick_Texture();

	void OpenMap();
	void SaveMapToImage(ImageExportMode exportMode);
	void LoadImageToMap(ImageExportMode importMode);
	void TakeMapSnapshot();

	void GenerateHeightMapMesh();
	void DestroyHeightMapMesh();
	void RefreshHeightmapRegion(int editMinX, int editMinZ, int editMaxX, int editMaxZ);

	void LoadTileTextures();
	void LoadTileTexture(std::wstring path, IDirect3DTexture9** tex);
	void LoadShaderTextures();
	void LoadShader(std::wstring path, IDirect3DTexture9** tex);
	void UnloadTileTextures();
	void CreateSphereMask();

	void LoadHeightmap(float min, float max);
	void SaveHeightmap();
	void PerformHeightmapOperation(int id, float val);
	float GetHeightmapPoint(float worldX, float worldZ);

	void SaveTileGrid();

	void GenerateTileGridMesh();
	void DestroyTileGridMesh();

	void GenerateFakeBlending();
	void DestroyFakeBlending();

	void GenerateSelectionMesh();
	void DestroySelectionMesh();

	void GeneratePassMapMesh(bool design);
	void DestroyPassMapMesh(bool design);
	void GeneratePassMap();

	void CreateColorMap();
	void DestroyColorMap();

	void RenderHeightMap();
	void RenderFakeBlending();
	void RenderTileGrid();
	void RenderSelection();
	void RenderPassMap(bool design);
	void RenderWaterMap();
	void RenderWorldNodes();
	void RenderWorldObjects();

	void RenderCube(Vector& pos, DWORD color, float size);
	void RenderModel(WorldNodeInfo* node, WorldNodeInfo* root, WorldObjectInfo* object, ModelServerEntry* serverEntry, Vector* drawPos);
	void RenderNode(WorldNodeInfo* node, WorldNodeInfo* root);
	void RenderObject(WorldObject* object);

	void OnMapLoaded();

	void DrawMainBar();
	void DrawMapInfo();
	void DrawGridEditor();
	void DrawToolbar();
	void DrawToolbar_TexturePicker();
	void DrawSidebar();

	void DrawGridTab();
	void DrawGridTab_EditControls();
	void DrawGridTab_Tiles();
	void DrawGridTab_Heightmap();
	void DrawGridTab_Colormap();
	void DrawGridTab_Passmap();
	void DrawGridTab_Watermap();
	void DrawWorldTab();
	void DrawCameraTab();

	void DrawWorldNodeNames();
	void DrawWorldNodeName(WorldNodeInfo* node, WorldNodeInfo* root, int index);

	void DrawWorldNodeList();
	void DrawWorldNode(WorldNodeInfo* node, std::vector<WorldNodeInfo>* children = nullptr);

	void DrawWorldObjectList();
	void DrawWorldObjectNode(WorldObject* obj);
	void DrawWorldObjectProperties(WorldObjectInfo* info);

	void DrawGameObjectTree(GameObjectFolder& folder);

	bool IsDraggingAllowed();

	void RefreshMap();

	float CalculateLight(int x, int z, int mapSize);
	void SetDefaultMapCameraView();

	void GetNodeDrawPos(WorldNodeInfo* node, WorldNodeInfo* root, Vector& drawPos);

	bool ImGuiWantsMouse();
};
std::wstring   SetPathFromButton(const wchar_t* filter, const wchar_t* ext, HWND hWnd);
std::wstring   SetSavePathFromButton(const wchar_t* filter, const wchar_t* ext, HWND hWnd);
extern eMapViewer viewer;