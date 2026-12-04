#pragma once
#include <string>
#include <vector>
#include "Vector.h"
#include "Quat.h"

// gameobjdefs.xml thank you

struct UnitProperties {
    float maxhp = 200.0f;
    float hpr = 0.5f;
    float manaTransfer = 0.0f;
    float mpr = 0.5f;
    float walkSpeed = 3.0f;
    float runSpeed = 4.0f;
    float fov = 30.0f;
    float attackRadius = 25.0f;
    int accuracy = 60;
    float shotDist = 20.0f;
    float attack = 50.0f;
    float criticalHit = 0.0f;
    float attackDelay = 1.0f;
    float colRadius = 0.0f;
    float ttl = 0.0f;
    float angleSpeed = 0.0f;
    int disbandAllow = 0;
    Vector meleeDamage = {};
    Vector armor = {};
    Vector resist = {};
    std::wstring meleeMagicList;
    std::wstring rangeMagicList;
    std::wstring deathMagicList;
    std::wstring blockedMagic;
    std::wstring ladenModelFile;
    std::wstring blood;
    std::wstring bloodStain;
    std::wstring gibs;
};


struct TroopProperties {
    int amount = 5;
    float rankDist = 2.0f;
    int wandering = 0;
    int restriction = 0;
    float formChaos = 0.0f;
    float price = 0.0f;
    int lp = 0;
    int magiclp = 0;
    int disbandAllow = 0;
    int level = 0;
    std::wstring nextLevel;
    std::wstring childModel;
    std::wstring repository;
};


struct TownLevel {
    std::wstring name;
    std::wstring modelFile;
    std::wstring population;
    std::wstring needResource;
    std::wstring consumption;
    std::wstring production;
    std::wstring peasants;
    std::wstring guards;
    std::wstring fighters;
    std::wstring caravans;
    std::wstring sellList;
};


struct ZoneInfo {
    std::wstring action;
    std::wstring offset;
    float radius = 0.0f;
};

struct TownProperties {
    float prosperityReg = 0.33f;
    float reproductTimeout = 10.0f;
    float fov = 40.0f;
    std::vector<TownLevel> levels;
    std::vector<ZoneInfo> zones;
};



struct LairProperties {
    std::wstring deadModelFile;
    std::wstring repository;
    std::wstring population;
    std::wstring guards;
    std::wstring fighters;
    std::wstring magicList;
    float reproductTimeout = 0.0f;
    float aggressiveness = 0.0f;
    int playerID = 0;
    std::vector<ZoneInfo> zones;
};


struct MineProperties {
    float loadingAmount = 50.0f;
    std::wstring resourceModel;
};


struct ChestProperties {
    std::wstring targetClasses;
    std::wstring resourceType;
    int playerPickUp = 0;
    int defaultAmount = 1;
    int level = 0;
    float price = 0.0f;
    std::wstring targetPrototype;
    std::wstring blockedMagic;
};


struct UpgradeEntry {
    std::map<std::wstring, std::wstring> modifiers;
};

struct GameObjectEntry {
    std::wstring modelName;
    std::wstring modelFile;
    std::wstring className;
    std::wstring folder;
    std::wstring type;
    std::wstring decisionMatrix;
    std::wstring group;
    std::wstring profession;
    std::wstring shotFile;
    float scale = 1.0f;
    bool showModel = true;

    UnitProperties unitProps;
    TroopProperties troopProps;
    TownProperties townProps;
    LairProperties lairProps;
    MineProperties mineProps;
    ChestProperties chestProps;
    std::vector<UpgradeEntry> upgrades;

    bool hasProperties = false;
};

struct GameObjectFolder {
    std::wstring name;
    std::wstring path; // full path like "Artifacts/Banners"
    std::vector<GameObjectEntry> models;
    std::vector<GameObjectFolder> subfolders;
};