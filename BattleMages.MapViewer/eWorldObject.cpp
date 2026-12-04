#include "eWorldObject.h"

int WorldObject::NumChildren()
{
    return (int)children.size();
}

EObjectClass GetObjectClass(std::wstring& className)
{
    if (className == L"Player") return OC_Player;
    if (className == L"Army") return OC_Army;
    if (className == L"Troop") return OC_Troop;
    if (className == L"Unit") return OC_Unit;
    if (className == L"Town") return OC_Town;
    if (className == L"Mine") return OC_Mine;
    if (className == L"Lair") return OC_Lair;
    if (className == L"Chest") return OC_Chest;
    if (className == L"Location") return OC_Location;
    if (className == L"Trigger") return OC_Trigger;
    if (className == L"ArmyGenerator") return OC_ArmyGenerator;
    return OC_Unknown;
}
