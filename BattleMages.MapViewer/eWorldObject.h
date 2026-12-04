// eWorldObject.h
#pragma once
#include "Vector.h"
#include "Quat.h"
#include <vector>
#include <string>
#include <map>
#include "eModelServer.h"

enum EObjectClass {
    OC_Unknown,
    OC_Player,
    OC_Army,
    OC_Troop,
    OC_Unit,
    OC_Town,
    OC_Mine,
    OC_Lair,
    OC_Chest,
    OC_Location,
    OC_Trigger,
    OC_ArmyGenerator
};

struct BaseObject {
    int Belong = 0;
    std::wstring ModelName;
    std::wstring name;
    std::wstring PrevModelName;
    std::wstring Repository;
    Vector pos = {};
    float angle = 0.0f;
};


struct LevelInfo {
    std::wstring name;
    std::wstring guards;
    std::wstring production;
    std::wstring population;
    std::wstring fighters;
    std::wstring consumption;
    std::wstring needResource;
    std::wstring peasants;
    std::wstring caravans;
    std::wstring sellList;
    std::wstring engineModelName;
    int maxPopulation = 0;
};


struct PlayerData {
    float curExp = 0.0f;
    float curScore = 0.0f;
    float mana = 0.0f;
    float maxMana = 0.0f;
    float mpr = 0.0f;
    float magicSkill = 0.0f;
    int gold = 0;
    int lp = 0;
    std::wstring schoolRank;
    std::wstring spellsLockStatus;
    std::wstring quickChargeList;
    std::wstring commonChargeList;
    float troopDiscount = 0.0f;
    float unitDiscount = 0.0f;
    float troopUpgradeDiscount = 0.0f;
    float linkHP = 0.0f;
    float questsXtraGrant = 0.0f;
    int lairMastery = 0;
    int tradeStatus = 0;
    int elapsedTime = 0;
};


struct TownData {
    int curLevel = 0;
    std::vector<LevelInfo> levels;
};


struct LairData {
    std::wstring population;
    std::wstring guards;
    std::wstring fighters;
    std::wstring magicList;
    float reproductTimeout = 0.0f;
    float aggressiveness = 0.0f;
    bool dynamicQuestMode = false;
};


struct LocationData {
    float radius = 0.0f;
    std::wstring targetClasses;
    std::wstring tolerance;
};


struct ChestData {
    int amount = 0;
};


struct TroopData {
    int promoLevel = 0;
};


struct ArmyGeneratorData {
    std::wstring army;
    std::wstring cargo;
    std::wstring startGameTime;
    std::wstring endGameTime;
    float everyGameMinute = 0.0f;
    int amount = 0;
    int productQuantity = 0;
    std::wstring commands;
};

class WorldObjectInfo {
public:
    EObjectClass objectClass = OC_Unknown;
    std::wstring className;
    BaseObject base;

    PlayerData player;
    TownData town;
    LairData lair;
    LocationData location;
    ChestData chest;
    TroopData troop;
    ArmyGeneratorData armyGen;

    ModelServerEntry modelCache = {};
    bool modelCached = false;
    bool modelFound = false;
};

class WorldObject {
public:
    WorldObjectInfo root;
    std::vector<WorldObject> children;

    int NumChildren();
};

EObjectClass GetObjectClass(std::wstring& className);