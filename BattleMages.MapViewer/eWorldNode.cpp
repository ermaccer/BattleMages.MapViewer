#include "eWorldNode.h"

std::string WorldNode::GetNodeID()
{
    std::string nodeName = root.GetName();
    std::string objectName = root.GetID();

    std::string nodeIDName = nodeName + "_" + objectName;

    return nodeIDName;
}

std::string WorldNodeInfo::GetName()
{
    std::string str(name.begin(), name.end());
    return  str;
}

std::string WorldNodeInfo::GetID()
{
    std::string str(id.begin(), id.end());
    return  str;
}

std::string WorldNodeInfo::GetClass()
{
    std::string str(className.begin(), className.end());
    return  str;
}
std::string WorldNodeInfo::GetPrettyName()
{
    std::string nodeName = GetName();
    std::string className = GetClass();
    std::string objectName = GetID();

    std::string prettyName = nodeName + "_" + objectName + " " + "(" + className + ")";
    return prettyName;
}

DWORD WorldNode_GetNodeColor(EWorldNodeClass nodeClass)
{
    DWORD color = D3DCOLOR_ARGB(255, 255, 255, 255);
    switch (nodeClass)
    {
    case NodeClass_Base:
        color = D3DCOLOR_ARGB(255, 180, 180, 180);
        break;
    case NodeClass_StaticModel:
        color = D3DCOLOR_ARGB(255, 255, 255, 0);
        break;
    case NodeClass_Particles:
        color = D3DCOLOR_ARGB(255, 0, 255, 0);
        break;
    case NodeClass_SoundSource:
        color = D3DCOLOR_ARGB(255, 0, 0, 255);
        break;
    case NodeClass_GameUnit:
        color = D3DCOLOR_ARGB(255, 255, 0, 255);
        break;
    case NodeClass_Unknown:
        break;
    default:
        break;
    }
    return color;
}

std::string WorldNode_GetShortClassName(EWorldNodeClass nodeClass)
{
    std::string className = "Unknown";

    switch (nodeClass)
    {
    case NodeClass_Base:
        className = "Generic";
        break;
    case NodeClass_StaticModel:
        className = "Static Model";
        break;
    case NodeClass_Particles:
        className = "Particles";
        break;
    case NodeClass_SoundSource:
        className = "Sound Source";
        break;
    case NodeClass_GameUnit:
        className = "Game Unit";
        break;
    default:
        break;
    }

    return className;
}
