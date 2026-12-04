#pragma once
#include <string>
#include <vector>
#include "xml/pugixml.hpp"
#include <d3d9.h>
#include <memory>
#include <map>
#include "Vector.h"
#include "Quat.h"
#include "eWorldNode.h"
#include "eWorldObject.h"
#include "eModelServer.h"
#include "ePassWeights.h"
#include "eGameObjects.h"


#define MAP_LEVELSIZE_TO_REALSIZE_MULT 16
#define MAP_LEVELSIZE_TO_GRIDSIZE_MULT 4
// 0x6DEC98 bmages_sod.exe
#define MAP_COMPRESSED_TO_RAW 0.29999998

#define MAP_BASELINE 0.0f
#define MAP_MAXIMUM_HEIGHT 2500.0f


#define MAP_BASESCALE 20.0f

struct TileInfo {
	std::wstring tileName;
	int angle;
};

struct TileMapInfo {
	std::wstring tilePath;
	int gridSize;
	std::vector<TileInfo> tiles;
};

struct WaterTile {
	float level;
	unsigned char flags; 
};

struct PassWeights {
	int MountainStartsAt;
	int SubMountainStartsAt;

	std::vector<PassWeight> weights;
};

struct RelationshipSet {
	int forwhom;
	std::wstring who;
	std::wstring tolerance;
};


class eMapLoader {
private:
	std::wstring m_strSslPath;
	std::wstring m_strMapPath;
	std::wstring m_strHighmap;
	std::wstring m_strTiles;
	std::wstring m_strColorMap;
	std::wstring m_strPassMap;
	std::wstring m_strPassDesign;
	std::wstring m_strServerDyn;
	std::wstring m_strWaterMap;

	std::vector<float> m_vecHeightMap;
	std::vector<WaterTile> m_vecWaterMap;

	Vector m_camDefaultPos;
	Vector m_camDefaultRot;

	TileMapInfo tiles;

	int m_nMinPlayerID = 0;
	int m_nMaxPlayerID = 0;
	std::wstring m_strDefaultTolerance;
	std::vector<RelationshipSet> m_vecRelationships;

	int m_nLevelSize;
	int m_nPassMapSize;
	float m_fWaterLevel;
	std::unique_ptr<char[]> m_colorMap;
	std::unique_ptr<unsigned char[]> m_passMap;
	std::unique_ptr<unsigned char[]> m_passDesign;


	int m_nLastNodeIndex;
public:
	std::vector<WorldNode> m_vecWorldNodes;
	std::vector<WorldObject> m_vecWorldObjects;
	std::vector<ModelServerEntry> m_staticModels;
	std::vector<ModelServerEntry> m_animatedModels;

	std::map<std::wstring, GameObjectEntry> m_gameObjectMap;
	GameObjectFolder m_gameObjectRoot;

	PassWeights m_passweights;


	int Load(std::wstring sslPath);

	int LoadEditorPassWeights();

	int LoadHighmap();
	int LoadGameObjects();

	int LoadTiles();
	int LoadColorMap();
	int LoadPassMap(bool design);
	int LoadWaterMap();
	int LoadWorldXML();
	int LoadDynsceneServer();
	int LoadStaticModelsXML();
	int LoadAnimatedModelsXML();
	void LoadAllStaticModels();
	void LoadAllAnimatedModels();

	void ParseVector(std::wstring str, Vector& v);

	void ParseNode(pugi::xml_node& node, WorldNodeInfo& info);
	void ParseObject(pugi::xml_node& node, WorldObjectInfo& info);
	void ParseObjectRecursive(pugi::xml_node& xmlNode, WorldObject& obj);
	void ParseModel(pugi::xml_document& doc, const wchar_t* type, bool isStatic);
	void ParseGameObjectFolder(pugi::xml_node folderNode, GameObjectFolder& folder, const std::wstring& parentPath);
	void ParseGameObjectProperties(pugi::xml_node modelNode, GameObjectEntry& entry);

	int GetMapSize();
	int GetLevelSize();
	int GetGridSize();

	float GetHeightMapPoint(int id);
	float GetMaxHeight();
	float GetMinHeight();
	float GetWaterMapPoint(int id);
	unsigned char GetWaterMapFlags(int id);
	float GetWaterLevel();
	int	  GetHeightMapPointNum();
	int GetPassMapSize();


	void SetHeightMapPoint(int id, float value);
	void SetWaterMapPoint(int id, float value);
	void SetWaterMapFlag(int id, unsigned char flag);
	void SetPassmapValue(int id, unsigned char value);
	void SetPassmapDesignValue(int id, unsigned char value);

	TileMapInfo& GetTiles();
	char* GetColorMapPixels();
	unsigned int   GetColorMapPoint(int id);

	char* GetPassMapData();
	char* GetPassMapDesignData();

	std::wstring GetMapPath();

	std::string GetCleanMapName();

	Vector GetDefaultCamView();
	Vector GetDefaultCamRot();

	int GetModelServerEntry(std::wstring ID, ModelServerEntry* out);
};

extern eMapLoader map;