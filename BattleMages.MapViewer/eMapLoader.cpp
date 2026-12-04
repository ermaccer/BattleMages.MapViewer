#include "eMapLoader.h"
#include <fstream>
#include "Common.h"
#include <filesystem>
#include <iostream>
#include "eMapViewer.h"
#include "eModelLoader.h"
#include <sstream>

eMapLoader map;

int eMapLoader::Load(std::wstring sslPath)
{
	viewer.SetStatusText("");
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(sslPath.c_str());
	m_strSslPath = L"";

	if (!result)
	{
		ErrorBox("XML Error: %s", result.description());
		return -1;
	}

	for (pugi::xml_node section : doc.child(L"Ini").children(L"Section"))
	{
		std::wstring name = section.attribute(L"name").as_string();

		if (name == L"LEVEL")
		{
			m_strMapPath = section.find_child_by_attribute(L"Key", L"name", L"PATH").child_value();
			m_strHighmap = section.find_child_by_attribute(L"Key", L"name", L"HIGHMAP").child_value();
			m_strTiles = section.find_child_by_attribute(L"Key", L"name", L"TILES").child_value();
			m_strColorMap = section.find_child_by_attribute(L"Key", L"name", L"COLORMAP").child_value();
			m_strPassMap = section.find_child_by_attribute(L"Key", L"name", L"PASSMAP").child_value();
			m_strPassDesign = section.find_child_by_attribute(L"Key", L"name", L"PASSMAP_DESIGN").child_value();
			m_strServerDyn = section.find_child_by_attribute(L"Key", L"name", L"SERVERDYN").child_value();
			m_strWaterMap = section.find_child_by_attribute(L"Key", L"name", L"DETMAP").child_value();
			m_nLevelSize = section.find_child_by_attribute(L"Key", L"name", L"LEVELSIZE").text().as_int();
			m_nPassMapSize = section.find_child_by_attribute(L"Key", L"name", L"PASSMAPSIZE").text().as_int();
			m_fWaterLevel = section.find_child_by_attribute(L"Key", L"name", L"WATERLEVEL").text().as_float();

		}
		if (name == L"CAMERA")
		{
			m_camDefaultPos.X = section.find_child_by_attribute(L"Key", L"name", L"X").text().as_float();
			m_camDefaultPos.Y = section.find_child_by_attribute(L"Key", L"name", L"Y").text().as_float();
			m_camDefaultPos.Z = section.find_child_by_attribute(L"Key", L"name", L"Z").text().as_float();

			m_camDefaultRot.X = section.find_child_by_attribute(L"Key", L"name", L"A").text().as_float();
			m_camDefaultRot.Y = section.find_child_by_attribute(L"Key", L"name", L"B").text().as_float();
			m_camDefaultRot.Z = section.find_child_by_attribute(L"Key", L"name", L"G").text().as_float();
		}
	}

	m_nLastNodeIndex = 0;
	bool success = true;

	success = LoadEditorPassWeights();
	success = LoadGameObjects();
	
	success = LoadHighmap();
	success = LoadTiles();
	success = LoadColorMap();
	success = LoadPassMap(false);
	success = LoadPassMap(true);
	success = LoadWaterMap();
	success = LoadWorldXML();
	success = LoadDynsceneServer();
	success = LoadStaticModelsXML();
	success = LoadAnimatedModelsXML();

	if (success)
	{
		m_strSslPath = sslPath;
		viewer.SetStatusText("Ready");
	}


	return success;
}

int eMapLoader::LoadEditorPassWeights()
{
	viewer.SwitchToWorkingFolder();

	std::wstring filePath = L"data\\editor\\passweights.xml";


	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());

	if (!result)
	{
		ErrorBox("Passweights XML Error: %s", result.description());
		return -1;
	}

	viewer.SetStatusText("Loading passweights.xml");

	pugi::xml_node root = doc.child(L"PassEdit");
	pugi::xml_node params = root.child(L"params");

	m_passweights.MountainStartsAt = params.attribute(L"MountainStartsAt").as_int();
	m_passweights.SubMountainStartsAt = params.attribute(L"SubMountainStartsAt").as_int();
	m_passweights.weights.clear();

	for (pugi::xml_node pass : root.children(L"pass"))
	{
		PassWeight pw;
		pw.index = pass.attribute(L"index").as_int();
		std::wstring wname = pass.attribute(L"name").as_string();
		pw.name = std::string(wname.begin(), wname.end());
		std::wstring colorStr = pass.attribute(L"color").as_string();

		swscanf(colorStr.c_str(), L"0x%X", &pw.color);
		m_passweights.weights.push_back(pw);
	}

	// add a fake remove button

	PassWeight pw_remove;
	pw_remove.index = 0x0;
	pw_remove.name = "None (Remove)";
	pw_remove.color = 0x0;
	m_passweights.weights.push_back(pw_remove);


	return 1;
}

int eMapLoader::LoadHighmap()
{
	if (m_strHighmap.empty())
	{
		ErrorBox("No height map path.");
		return 0;
	}

	viewer.SwitchToWorkingFolder();


	m_vecHeightMap.clear();

	std::wstring filePath = m_strMapPath + L"\\" + m_strHighmap;

	unsigned int fileSize = std::filesystem::file_size(filePath);

	bool isCompressed = false;

	int testShort = (int)sqrtf(static_cast<float>(fileSize) / 2);
	int testFloat = (int)sqrtf(static_cast<float>(fileSize) / 4);

	if ((testShort * testShort) * 2 == fileSize)
		isCompressed = true;
	else if ((testFloat * testFloat) * 4 == fileSize)
		isCompressed = false;

	int mapSize = GetMapSize();
	std::ifstream pHighmap(filePath, std::ifstream::binary);

	if (!pHighmap)
	{
		ErrorBox("Failed to open height map file \"%ws\".", filePath.c_str());
		return 0;
	}

	viewer.SetStatusText("Loading heightmap");

	for (int i = 0; i < mapSize * mapSize; i++)
	{
		float point = 0.0f;
		if (isCompressed)
		{
			unsigned short compressedPoint = 0;
			pHighmap.read((char*)&compressedPoint, sizeof(unsigned short));
			point = compressedPoint * MAP_COMPRESSED_TO_RAW;
		}
		else
		{
			pHighmap.read((char*)&point, sizeof(float));
		}

		m_vecHeightMap.push_back(point);
	}

	pHighmap.close();
	return 1;
}

int eMapLoader::LoadGameObjects()
{
	viewer.SwitchToWorkingFolder();
	std::wstring filePath = L"data\\gamedata\\gameobjects.xml";
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());
	if (!result)
	{
		ErrorBox("GameObjects XML Error: %s", result.description());
		return -1;
	}
	viewer.SetStatusText("Loading gameobjects.xml");

	m_gameObjectMap.clear();
	m_gameObjectRoot = {};
	m_gameObjectRoot.name = L"Root";

	pugi::xml_node root = doc.child(L"Models");
	for (pugi::xml_node folder : root.children(L"Folder"))
	{
		GameObjectFolder sub;
		ParseGameObjectFolder(folder, sub, L"");
		m_gameObjectRoot.subfolders.push_back(sub);
	}

	for (pugi::xml_node model : root.children(L"model"))
	{
		GameObjectEntry entry;
		entry.modelName = model.attribute(L"ModelName").as_string();
		entry.modelFile = model.attribute(L"ModelFile").as_string();
		entry.className = model.attribute(L"Class").as_string();
		entry.scale = model.attribute(L"Scale").as_float(1.0f);
		entry.showModel = model.attribute(L"ShowModel").as_int();
		entry.folder = L"";
		m_gameObjectRoot.models.push_back(entry);
		m_gameObjectMap[entry.modelName] = entry;
	}

	return 1;
}

int eMapLoader::LoadTiles()
{
	if (m_strTiles.empty())
	{
		ErrorBox("No tiles path.");
		return 0;
	}

	viewer.SwitchToWorkingFolder();
	tiles.tiles.clear();

	std::wstring filePath = m_strMapPath + L"\\" + m_strTiles;

	std::ifstream pTiles(filePath);

	if (!pTiles)
	{
		ErrorBox("Failed to open tiles file \"%ws\".", filePath.c_str());
		return 0;
	}
	viewer.SetStatusText("Loading tiles");
	std::string tilePath;
	std::getline(pTiles, tilePath);

	std::wstring tilePathW(tilePath.begin(), tilePath.end());
	tiles.tilePath = tilePathW;

	pTiles >> tiles.gridSize;
	
	tiles.tiles.resize(tiles.gridSize * tiles.gridSize);

	for (int x = 0; x < tiles.gridSize; x++)
	{
		for (int y = 0; y < tiles.gridSize; y++)
		{
			std::string tileName;
			int angle = 0;
			pTiles >> tileName >> angle;

			std::wstring tileNameW(tileName.begin(), tileName.end());
			// lowercase so map looks up everything as sometimes textures are eg IceRiver.shader
			std::transform(tileNameW.begin(), tileNameW.end(), tileNameW.begin(), tolower);

			TileInfo tile;
			tile.angle = angle;
			tile.tileName = tileNameW;
			tiles.tiles[x * tiles.gridSize + y] = tile;
		}
	}


	return 1;
}

int eMapLoader::LoadColorMap()
{
	if (m_strColorMap.empty())
	{
		ErrorBox("No color map path.");
		return 0;
	}

	viewer.SwitchToWorkingFolder();

	std::wstring filePath = m_strMapPath + L"\\" + m_strColorMap;
	std::ifstream colorMap(filePath, std::ifstream::binary);

	if (!colorMap)
	{
		ErrorBox("Failed to open color map file \"%ws\".", filePath.c_str());
		return 0;
	}
	viewer.SetStatusText("Loading colormap");
	// rgba
	int colorMapSize = map.GetMapSize() * map.GetMapSize() * sizeof(int);
	m_colorMap = std::make_unique<char[]>(colorMapSize);
	colorMap.read(m_colorMap.get(), colorMapSize);

	colorMap.close();
	return 1;
}

int eMapLoader::LoadPassMap(bool design)
{
	std::wstring targetMap;
	if (design)
	{
		if (m_strPassDesign.empty())
		{
			ErrorBox("No pass map design path.");
			return 0;
		}
		targetMap = m_strPassDesign;
	}
	else
	{
		if (m_strPassMap.empty())
		{
			ErrorBox("No pass map path.");
			return 0;
		}
		targetMap = m_strPassMap;

	}

	viewer.SwitchToWorkingFolder();

	std::wstring filePath = m_strMapPath + L"\\" + targetMap;
	std::ifstream passMap(filePath, std::ifstream::binary);

	if (!passMap)
	{
		ErrorBox("Failed to open pass map file \"%ws\".", filePath.c_str());
		return 0;
	}

	viewer.SetStatusText("Loading passmap %d", design);
	int passMapFileSize = map.GetMapSize() * map.GetLevelSize() * m_nPassMapSize;
	if (design)
	{
		m_passDesign = std::make_unique<unsigned char[]>(passMapFileSize);
		passMap.read((char*)m_passDesign.get(), passMapFileSize);
	}
	else
	{
		m_passMap = std::make_unique<unsigned char[]>(passMapFileSize);
		passMap.read((char*)m_passMap.get(), passMapFileSize);
	}

	passMap.close();
	return 1;
}

int eMapLoader::LoadWaterMap()
{
	if (m_strWaterMap.empty())
	{
		ErrorBox("No water map path.");
		return 0;
	}

	viewer.SwitchToWorkingFolder();

	m_vecWaterMap.clear();

	std::wstring filePath = m_strMapPath + L"\\" + m_strWaterMap;
	std::ifstream waterMap(filePath, std::ifstream::binary);

	if (!waterMap)
	{
		ErrorBox("Failed to open water map file \"%ws\".", filePath.c_str());
		return 0;
	}
	viewer.SetStatusText("Loading watermap");
	int waterMapSize = map.GetGridSize() * map.GetGridSize();
	for (int i = 0; i < waterMapSize; i++)
	{
		WaterTile waterTile;

		unsigned short tile;
		waterMap.read((char*)&tile, sizeof(short));

		unsigned char tileFlags = (tile >> 15) & 0x1;
		unsigned short level = tile & 0x7FFF;


		float waterLevel = level * MAP_COMPRESSED_TO_RAW;

		waterTile.level = waterLevel;
		waterTile.flags = tileFlags;
		m_vecWaterMap.push_back(waterTile);
	}
	waterMap.close();
	return 1;
}

int eMapLoader::LoadWorldXML()
{
	viewer.SwitchToWorkingFolder();
	m_vecWorldNodes.clear();

	std::wstring filePath = m_strMapPath + L"\\" + L"world.xml";

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());

	if (!result)
	{
		ErrorBox("World XML Error: %s", result.description());
		return -1;
	}
	viewer.SetStatusText("Loading world.xml");
	for (pugi::xml_node rootNode : doc.child(L"World").children(L"Node"))
	{
		// root

		WorldNode node = {};
		WorldNodeInfo rootInfo = {};

		ParseNode(rootNode, rootInfo);


		node.root = rootInfo;
		node.root.numID = m_nLastNodeIndex;
		m_nLastNodeIndex++;

		for (pugi::xml_node child : rootNode.children(L"Node"))
		{
			WorldNodeInfo childInfo = {};

			ParseNode(child, childInfo);

			childInfo.numID = m_nLastNodeIndex;
			node.nodes.push_back(childInfo);

			m_nLastNodeIndex++;
		}

		m_vecWorldNodes.push_back(node);
	}

	return 1;
}

int eMapLoader::LoadDynsceneServer()
{
	viewer.SwitchToWorkingFolder();
	m_vecWorldObjects.clear();
	std::wstring filePath = m_strMapPath + L"\\" + m_strServerDyn;
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());
	if (!result)
	{
		ErrorBox("Dynscene XML Error: %s", result.description());
		return -1;
	}
	viewer.SetStatusText("Loading %ws", m_strServerDyn.c_str());

	pugi::xml_node scene = doc.child(L"Scene");

	pugi::xml_node rel = scene.child(L"relationship");
	if (rel)
	{
		m_nMinPlayerID = rel.attribute(L"MinPlayerID").as_int(0);
		m_nMaxPlayerID = rel.attribute(L"MaxPlayerID").as_int(0);
		m_strDefaultTolerance = rel.attribute(L"DefaultTolerance").as_string();

		for (pugi::xml_node set : rel.children(L"set"))
		{
			RelationshipSet rs;
			rs.forwhom = set.attribute(L"forwhom").as_int(0);
			rs.who = set.attribute(L"who").as_string();
			rs.tolerance = set.attribute(L"tolerance").as_string();
			m_vecRelationships.push_back(rs);
		}
	}

	for (pugi::xml_node rootNode : scene.children(L"object"))
	{
		WorldObject obj;
		ParseObjectRecursive(rootNode, obj);
		m_vecWorldObjects.push_back(obj);
	}

	return 1;
}

int eMapLoader::LoadStaticModelsXML()
{
	viewer.SwitchToWorkingFolder();

	std::wstring filePath = L"data\\models\\staticmodels.xml";


	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());

	if (!result)
	{
		ErrorBox("Staticmodels XML Error: %s", result.description());
		return -1;
	}

	viewer.SetStatusText("Loading staticmodels.xml");
	ParseModel(doc, L"StaticModels", true);
	LoadAllStaticModels();

	return 1;
}

int eMapLoader::LoadAnimatedModelsXML()
{
	viewer.SwitchToWorkingFolder();

	std::wstring filePath = L"data\\models\\animmodels.xml";


	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(filePath.c_str());

	if (!result)
	{
		ErrorBox("Animmodels XML Error: %s", result.description());
		return -1;
	}

	viewer.SetStatusText("Loading animmodels.xml");
	ParseModel(doc, L"AnimatedModels", false);
	LoadAllAnimatedModels();

	return 1;
}

void eMapLoader::LoadAllStaticModels()
{
	viewer.SetStatusText("Loading static models (GSM)");
	for (auto& staticModel : m_staticModels)
	{
		int result = modelLoader.LoadModel(staticModel.file);
	}
}

void eMapLoader::LoadAllAnimatedModels()
{
	viewer.SetStatusText("Loading animated models (SAM)");
	for (auto& animModel : m_animatedModels)
	{
		int result = modelLoader.LoadModel(animModel.file);
	}
}

void eMapLoader::ParseVector(std::wstring str, Vector& v)
{
	v = {};
	swscanf(str.c_str(), L"%f %f %f", &v.X, &v.Y, &v.Z);
}

void eMapLoader::ParseNode(pugi::xml_node& node, WorldNodeInfo& info)
{
	info.scale = { 1.0f, 1.0f, 1.0f };
	info.rot = {};
	info.org = {};
	info.orgRel = false;

	info.className = node.attribute(L"class").as_string();
	info.name = node.attribute(L"name").as_string();
	info.id = node.attribute(L"id").as_string();

	EWorldNodeClass nodeClass = NodeClass_Unknown;

	if (info.className == L"NodeStaticModel")
		nodeClass = NodeClass_StaticModel;
	else if (info.className == L"Node")
		nodeClass = NodeClass_Base;
	else if (info.className == L"NodeParticles")
		nodeClass = NodeClass_Particles;
	else if (info.className == L"NodeSoundSource")
		nodeClass = NodeClass_SoundSource;
	else if (info.className == L"NodeGameUnit")
		nodeClass = NodeClass_GameUnit;

	info.nodeClass = nodeClass;
	

	if (node.attribute(L"org"))
	{
		std::wstring pos = node.attribute(L"org").as_string();
		std::wstringstream posss(pos);

		posss >> info.org.X >> info.org.Y >> info.org.Z;
	}

	if (node.attribute(L"rot"))
	{
		std::wstring rot = node.attribute(L"rot").as_string();
		std::wstringstream rotss(rot);

		rotss >> info.rot.X >> info.rot.Y >> info.rot.Z >> info.rot.W;
	}


	if (node.attribute(L"scale"))
	{
		std::wstring scale = node.attribute(L"scale").as_string();
		std::wstringstream scaless(scale);

		scaless >> info.scale.X >> info.scale.Z >> info.scale.Y;
	}

	info.orgRel = node.attribute(L"orgRel").as_bool();
}

void eMapLoader::ParseObject(pugi::xml_node& node, WorldObjectInfo& info)
{
	info.base.angle = 0.0f;
	info.base.pos = {};

	info.className = node.attribute(L"ClassName").as_string();
	info.objectClass = GetObjectClass(info.className);
	info.base.name = node.attribute(L"name").as_string();
	info.base.ModelName = node.attribute(L"ModelName").as_string();
	info.base.PrevModelName = node.attribute(L"PrevModelName").as_string();
	info.base.Repository = node.attribute(L"Repository").as_string();
	info.base.angle = node.attribute(L"Angle").as_float();
	info.base.Belong = node.attribute(L"Belong").as_int();

	if (node.attribute(L"pos"))
	{
		std::wstring pos = node.attribute(L"pos").as_string();
		swscanf(pos.c_str(), L"(%f,%f,%f)", &info.base.pos.X, &info.base.pos.Y, &info.base.pos.Z);
	}

	switch (info.objectClass)
	{
	case OC_Player:
		info.player.curExp = node.attribute(L"Cur_Exp").as_float(0.0f);
		info.player.curScore = node.attribute(L"Cur_Score").as_float(0.0f);
		info.player.mana = node.attribute(L"mana").as_float(0.0f);
		info.player.maxMana = node.attribute(L"maxmana").as_float(0.0f);
		info.player.mpr = node.attribute(L"mpr").as_float(0.0f);
		info.player.magicSkill = node.attribute(L"magic_skill").as_float(0.0f);
		info.player.gold = node.attribute(L"gold").as_int(0);
		info.player.lp = node.attribute(L"lp").as_int(0);
		info.player.schoolRank = node.attribute(L"school_rank").as_string();
		info.player.spellsLockStatus = node.attribute(L"SpellsLockStatus").as_string();
		info.player.quickChargeList = node.attribute(L"QuickChargeList").as_string();
		info.player.commonChargeList = node.attribute(L"CommonChargeList").as_string();
		info.player.troopDiscount = node.attribute(L"TroopDiscount").as_float(0.0f);
		info.player.unitDiscount = node.attribute(L"UnitDiscount").as_float(0.0f);
		info.player.troopUpgradeDiscount = node.attribute(L"TroopUpgradeDiscount").as_float(0.0f);
		info.player.linkHP = node.attribute(L"LinkHP").as_float(0.0f);
		info.player.questsXtraGrant = node.attribute(L"QuestsXtraGrant").as_float(0.0f);
		info.player.lairMastery = node.attribute(L"LairMastery").as_int(0);
		info.player.tradeStatus = node.attribute(L"TradeStatus").as_int(0);
		info.player.elapsedTime = node.attribute(L"ElapsedTime").as_int(0);
		break;
	case OC_Town:
		info.town.curLevel = node.attribute(L"CurLevel").as_int(0);
		for (pugi::xml_node levelsNode : node.children(L"Levels"))
		{
			for (pugi::xml_node level : levelsNode.children(L"Level"))
			{
				LevelInfo li;
				li.name = level.attribute(L"Level_Name").as_string();
				li.guards = level.attribute(L"Level_Guards").as_string();
				li.production = level.attribute(L"Level_Production").as_string();
				li.population = level.attribute(L"Level_Population").as_string();
				li.fighters = level.attribute(L"Level_Fighters").as_string();
				li.consumption = level.attribute(L"Level_Consumption").as_string();
				li.needResource = level.attribute(L"Level_NeedResource").as_string();
				li.peasants = level.attribute(L"Level_Peasants").as_string();
				li.caravans = level.attribute(L"Level_Caravans").as_string();
				li.sellList = level.attribute(L"Level_SellList").as_string();
				li.engineModelName = level.attribute(L"Level_EngineModelName").as_string();
				li.maxPopulation = level.attribute(L"Level_MaxPopulation").as_int();
				info.town.levels.push_back(li);
			}
		}
		break;
	case OC_Lair:
		info.lair.population = node.attribute(L"Population").as_string();
		info.lair.guards = node.attribute(L"Guards").as_string();
		info.lair.fighters = node.attribute(L"Fighters").as_string();
		info.lair.magicList = node.attribute(L"MagicList").as_string();
		info.lair.reproductTimeout = node.attribute(L"ReproductTimeOut").as_float();
		info.lair.aggressiveness = node.attribute(L"Aggressiveness").as_float();
		info.lair.dynamicQuestMode = node.attribute(L"DynamicQuestMode").as_int();
		break;
	case OC_Location:
		info.location.radius = node.attribute(L"radius").as_float();
		info.location.targetClasses = node.attribute(L"TargetClasses").as_string();
		info.location.tolerance = node.attribute(L"tolerance").as_string();
		break;
	case OC_Chest:
		info.chest.amount = node.attribute(L"Amount").as_int(0);
		break;
	case OC_Troop:
		info.troop.promoLevel = node.attribute(L"PromoLevel").as_int();
		break;
	case OC_ArmyGenerator:
		info.armyGen.army = node.attribute(L"Army").as_string();
		info.armyGen.cargo = node.attribute(L"Cargo").as_string();
		info.armyGen.startGameTime = node.attribute(L"StartGameTime").as_string();
		info.armyGen.endGameTime = node.attribute(L"EndGameTime").as_string();
		info.armyGen.everyGameMinute = node.attribute(L"EveryGameMinute").as_float();
		info.armyGen.amount = node.attribute(L"Amount").as_int();
		info.armyGen.productQuantity = node.attribute(L"ProductQuantity").as_int();
		info.armyGen.commands = node.attribute(L"Commands").as_string();
		break;
	default:
		break;
	}

}

void eMapLoader::ParseObjectRecursive(pugi::xml_node& node, WorldObject& obj)
{
	ParseObject(node, obj.root);

	for (pugi::xml_node childNode : node.children(L"object"))
	{
		WorldObject child;
		ParseObjectRecursive(childNode, child);
		obj.children.push_back(child);
	}
}

void eMapLoader::ParseModel(pugi::xml_document& doc, const wchar_t* type, bool isStatic)
{
	for (pugi::xml_node modelNode : doc.child(type).children(L"model"))
	{
		ModelServerEntry model;
		model.id = modelNode.attribute(L"id").as_string();
		model.file = modelNode.attribute(L"file").as_string();
		model.isStatic = isStatic;
		if (isStatic)
			m_staticModels.push_back(model);
		else
			m_animatedModels.push_back(model);
	}
}

void eMapLoader::ParseGameObjectFolder(pugi::xml_node folderNode, GameObjectFolder& folder, const std::wstring& parentPath)
{
	folder.name = folderNode.attribute(L"Name").as_string();
	folder.path = parentPath.empty() ? folder.name : parentPath + L"/" + folder.name;

	for (pugi::xml_node model : folderNode.children(L"model"))
	{
		GameObjectEntry entry;
		entry.modelName = model.attribute(L"ModelName").as_string();
		entry.modelFile = model.attribute(L"ModelFile").as_string();
		entry.className = model.attribute(L"Class").as_string();
		entry.scale = model.attribute(L"Scale").as_float(1.0f);
		entry.showModel = model.attribute(L"ShowModel").as_int(1) == 1;
		entry.folder = folder.path;

		ParseGameObjectProperties(model, entry);

		folder.models.push_back(entry);
		m_gameObjectMap[entry.modelName] = entry;
	}

	for (pugi::xml_node sub : folderNode.children(L"Folder"))
	{
		GameObjectFolder subfolder;
		ParseGameObjectFolder(sub, subfolder, folder.path);
		folder.subfolders.push_back(subfolder);
	}
}

void eMapLoader::ParseGameObjectProperties(pugi::xml_node modelNode, GameObjectEntry& entry)
{
	entry.type = modelNode.attribute(L"Type").as_string();
	entry.decisionMatrix = modelNode.attribute(L"DecisionMatrix").as_string();
	entry.group = modelNode.attribute(L"Group").as_string();
	entry.profession = modelNode.attribute(L"Profession").as_string();
	entry.shotFile = modelNode.attribute(L"ShotFile").as_string();

	pugi::xml_node props = modelNode.child(L"Properties");
	if (!props)
		return;

	entry.hasProperties = true;

	if (entry.className == L"Unit")
	{
		UnitProperties& u = entry.unitProps;
		u.maxhp = props.attribute(L"maxhp").as_float(u.maxhp);
		u.hpr = props.attribute(L"hpr").as_float(u.hpr);
		u.manaTransfer = props.attribute(L"ManaTransfer").as_float(u.manaTransfer);
		u.mpr = props.attribute(L"mpr").as_float(u.mpr);
		u.walkSpeed = props.attribute(L"WalkSpeed").as_float(u.walkSpeed);
		u.runSpeed = props.attribute(L"RunSpeed").as_float(u.runSpeed);
		u.fov = props.attribute(L"fov").as_float(u.fov);
		u.attackRadius = props.attribute(L"AttackRadius").as_float(u.attackRadius);
		u.accuracy = props.attribute(L"Accuracy").as_int(u.accuracy);
		u.shotDist = props.attribute(L"ShotDist").as_float(u.shotDist);
		u.attack = props.attribute(L"Attack").as_float(u.attack);
		u.criticalHit = props.attribute(L"CriticalHit").as_float(u.criticalHit);
		u.attackDelay = props.attribute(L"AttackDelay").as_float(u.attackDelay);
		u.colRadius = props.attribute(L"ColRadius").as_float(0.0f);
		u.ttl = props.attribute(L"ttl").as_float(0.0f);
		u.angleSpeed = props.attribute(L"AngleSpeed").as_float(0.0f);
		u.disbandAllow = props.attribute(L"DisbandAllow").as_int(0);
		u.meleeMagicList = props.attribute(L"MeleeMagicList").as_string();
		u.rangeMagicList = props.attribute(L"RangeMagicList").as_string();
		u.deathMagicList = props.attribute(L"DeathMagicList").as_string();
		u.blockedMagic = props.attribute(L"BlockedMagic").as_string();
		u.ladenModelFile = props.attribute(L"LadenModelFile").as_string();
		u.blood = props.attribute(L"Blood").as_string();
		u.bloodStain = props.attribute(L"BloodStain").as_string();
		u.gibs = props.attribute(L"Gibs").as_string();

		if (props.attribute(L"MeleeDamage"))
			ParseVector(props.attribute(L"MeleeDamage").as_string(), u.meleeDamage);
		if (props.attribute(L"Armor"))
			ParseVector(props.attribute(L"Armor").as_string(), u.armor);
		if (props.attribute(L"resist"))
			ParseVector(props.attribute(L"resist").as_string(), u.resist);

		for (pugi::xml_node upg : modelNode.children(L"Upgrade"))
		{
			UpgradeEntry ue;
			for (pugi::xml_attribute attr : upg.attributes())
				ue.modifiers[attr.name()] = attr.as_string();
			entry.upgrades.push_back(ue);
		}
	}
	else if (entry.className == L"Troop")
	{
		TroopProperties& t = entry.troopProps;
		t.amount = props.attribute(L"amount").as_int(t.amount);
		t.rankDist = props.attribute(L"RANK_dist").as_float(t.rankDist);
		t.wandering = props.attribute(L"Wandering").as_int(0);
		t.restriction = props.attribute(L"Restriction").as_int(0);
		t.formChaos = props.attribute(L"FormChaos").as_float(0.0f);
		t.price = props.attribute(L"Price").as_float(0.0f);
		t.lp = props.attribute(L"lp").as_int(0);
		t.magiclp = props.attribute(L"magiclp").as_int(0);
		t.disbandAllow = props.attribute(L"DisbandAllow").as_int(0);
		t.level = props.attribute(L"Level").as_int(0);
		t.nextLevel = props.attribute(L"NextLevel").as_string();
		t.childModel = props.attribute(L"ChildModel").as_string();
		t.repository = props.attribute(L"Repository").as_string();

		for (pugi::xml_node upg : modelNode.children(L"upgrade"))
		{
			UpgradeEntry ue;
			for (pugi::xml_attribute attr : upg.attributes())
				ue.modifiers[attr.name()] = attr.as_string();
			entry.upgrades.push_back(ue);
		}
	}
	else if (entry.className == L"Town")
	{
		TownProperties& t = entry.townProps;
		t.prosperityReg = props.attribute(L"ProsperityReg").as_float(t.prosperityReg);
		t.reproductTimeout = props.attribute(L"ReproductTimeOut").as_float(t.reproductTimeout);
		t.fov = props.attribute(L"fov").as_float(t.fov);

		for (pugi::xml_node level : props.children(L"Level"))
		{
			TownLevel tl;
			tl.name = level.attribute(L"Name").as_string();
			tl.modelFile = level.attribute(L"ModelFile").as_string();
			tl.population = level.attribute(L"Population").as_string();
			tl.needResource = level.attribute(L"NeedResource").as_string();
			tl.consumption = level.attribute(L"Consumption").as_string();
			tl.production = level.attribute(L"Production").as_string();
			tl.peasants = level.attribute(L"Peasants").as_string();
			tl.guards = level.attribute(L"Guards").as_string();
			tl.fighters = level.attribute(L"Fighters").as_string();
			tl.caravans = level.attribute(L"Caravans").as_string();
			tl.sellList = level.attribute(L"SellList").as_string();
			t.levels.push_back(tl);
		}

		for (pugi::xml_node zone : props.children(L"zone"))
		{
			ZoneInfo zi;
			zi.action = zone.attribute(L"action").as_string();
			zi.offset = zone.attribute(L"offset").as_string();
			zi.radius = zone.attribute(L"radius").as_float(0.0f);
			t.zones.push_back(zi);
		}
	}
	else if (entry.className == L"Lair")
	{
		LairProperties& l = entry.lairProps;
		l.deadModelFile = props.attribute(L"DeadModelFile").as_string();
		l.repository = props.attribute(L"Repository").as_string();
		l.population = props.attribute(L"Population").as_string();
		l.guards = props.attribute(L"Guards").as_string();
		l.fighters = props.attribute(L"Fighters").as_string();
		l.magicList = props.attribute(L"MagicList").as_string();
		l.reproductTimeout = props.attribute(L"ReproductTimeOut").as_float(0.0f);
		l.aggressiveness = props.attribute(L"Aggressiveness").as_float(0.0f);
		l.playerID = props.attribute(L"PlayerID").as_int(0);

		for (pugi::xml_node zone : props.children(L"zone"))
		{
			ZoneInfo zi;
			zi.action = zone.attribute(L"action").as_string();
			zi.offset = zone.attribute(L"offset").as_string();
			zi.radius = zone.attribute(L"radius").as_float(0.0f);
			l.zones.push_back(zi);
		}
	}
	else if (entry.className == L"Mine")
	{
		MineProperties& m = entry.mineProps;
		m.loadingAmount = props.attribute(L"LoadingAmount").as_float(m.loadingAmount);
		m.resourceModel = props.attribute(L"ResourceModel").as_string();
	}
	else if (entry.className == L"Chest")
	{
		ChestProperties& c = entry.chestProps;
		c.targetClasses = props.attribute(L"TargetClasses").as_string();
		c.resourceType = props.attribute(L"ResourceType").as_string();
		c.playerPickUp = props.attribute(L"PlayerPickUp").as_int(0);
		c.defaultAmount = props.attribute(L"DefaultAmount").as_int(1);
		c.level = props.attribute(L"Level").as_int(0);
		c.price = props.attribute(L"Price").as_float(0.0f);
		c.targetPrototype = props.attribute(L"TargetPrototype").as_string();
		c.blockedMagic = props.attribute(L"BlockedMagic").as_string();
	}
}

int eMapLoader::GetMapSize()
{
	return m_nLevelSize * MAP_LEVELSIZE_TO_REALSIZE_MULT;
}

int eMapLoader::GetLevelSize()
{
	return m_nLevelSize;
}

int eMapLoader::GetGridSize()
{
	return m_nLevelSize * MAP_LEVELSIZE_TO_GRIDSIZE_MULT;
}

float eMapLoader::GetHeightMapPoint(int id)
{
	return m_vecHeightMap[id];
}

float eMapLoader::GetMaxHeight()
{
	float maxH = m_vecHeightMap[0];
	for (unsigned int i = 0; i < m_vecHeightMap.size(); i++)
	{		
		if (m_vecHeightMap[i] > maxH) 
			maxH = m_vecHeightMap[i];
	}

	return maxH;
}

float eMapLoader::GetMinHeight()
{
	float minH = m_vecHeightMap[0];
	for (unsigned int i = 0; i < m_vecHeightMap.size(); i++)
	{
		if (m_vecHeightMap[i] < minH)
			minH = m_vecHeightMap[i];
	}

	return minH;
}

float eMapLoader::GetWaterMapPoint(int id)
{
	return m_vecWaterMap[id].level;
}

unsigned char eMapLoader::GetWaterMapFlags(int id)
{
	return m_vecWaterMap[id].flags;
}

float eMapLoader::GetWaterLevel()
{
	return m_fWaterLevel;
}

int eMapLoader::GetHeightMapPointNum()
{
	return m_vecHeightMap.size();
}

int eMapLoader::GetPassMapSize()
{
	return m_nLevelSize * 8;
}

void eMapLoader::SetHeightMapPoint(int id, float value)
{
	if (value > MAP_MAXIMUM_HEIGHT)
		value = MAP_MAXIMUM_HEIGHT;
	if (value < 0)
		value = 0;
	m_vecHeightMap[id] = value;
}

void eMapLoader::SetWaterMapPoint(int id, float value)
{
	m_vecWaterMap[id].level = value;
}

void eMapLoader::SetWaterMapFlag(int id, unsigned char flag)
{
	m_vecWaterMap[id].flags = flag;
}

void eMapLoader::SetPassmapValue(int id, unsigned char value)
{
	m_passMap[id] = value;
}

void eMapLoader::SetPassmapDesignValue(int id, unsigned char value)
{
	m_passDesign[id] = value;
}

TileMapInfo& eMapLoader::GetTiles()
{
	return tiles;
}

char* eMapLoader::GetColorMapPixels()
{
	return m_colorMap.get();
}

unsigned int eMapLoader::GetColorMapPoint(int id)
{
	return ((unsigned int*)m_colorMap.get())[id];
}

char* eMapLoader::GetPassMapData()
{
	return (char*)m_passMap.get();
}

char* eMapLoader::GetPassMapDesignData()
{
	return (char*)m_passDesign.get();
}

std::wstring eMapLoader::GetMapPath()
{
	return m_strSslPath;
}

std::string eMapLoader::GetCleanMapName()
{
	std::wstring wstr = map.GetMapPath();
	std::string mapPath(wstr.begin(), wstr.end());
	mapPath = mapPath.substr(mapPath.find_last_of("\\") + 1);
	mapPath = mapPath.substr(0, mapPath.find_last_of("."));

	return mapPath;
}

Vector eMapLoader::GetDefaultCamView()
{
	return m_camDefaultPos;
}

Vector eMapLoader::GetDefaultCamRot()
{
	return m_camDefaultRot;
}

int eMapLoader::GetModelServerEntry(std::wstring ID, ModelServerEntry* out)
{
	for (unsigned int i = 0; i < m_staticModels.size(); i++)
	{
		if (m_staticModels[i].id == ID)
		{
			*out = m_staticModels[i];
			return 1;
		}
	}
	for (unsigned int i = 0; i < m_animatedModels.size(); i++)
	{
		if (m_animatedModels[i].id == ID)
		{
			*out = m_animatedModels[i];
			return 1;
		}
	}

	return 0;
}

