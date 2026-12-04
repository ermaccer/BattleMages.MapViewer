#pragma once
#include <vector>
#include <string>
#include "Vector.h"
#include "Quat.h"
#include "eModelServer.h"
#include <d3d9.h>

enum EWorldNodeClass {
	NodeClass_Base,
	NodeClass_StaticModel,
	NodeClass_Particles,
	NodeClass_SoundSource,
	NodeClass_GameUnit,
	NodeClass_Unknown,
	NodeClass_MAX
	//NodeClass
};


class WorldNodeInfo {
public:
	EWorldNodeClass nodeClass;
	std::wstring name;
	std::wstring className;
	Vector org;
	Vector scale;
	bool orgRel; // glue to the ground
	Quat rot;
	std::wstring id;

	int numID;

	std::string GetName();
	std::string GetID();
	std::string GetClass();

	std::string GetPrettyName();

	// cache to speed up drawing
	ModelServerEntry modelCache = {};
	bool modelCached = false;
	bool modelFound = false;
};

class WorldNode {
public:
	WorldNodeInfo root;
	std::vector<WorldNodeInfo> nodes;

	unsigned int NumChildren();
	std::string GetNodeID();
};

DWORD WorldNode_GetNodeColor(EWorldNodeClass nodeClass);
std::string WorldNode_GetShortClassName(EWorldNodeClass nodeClass);