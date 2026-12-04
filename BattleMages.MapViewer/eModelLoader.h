#pragma once
#include <d3d9.h>
#include "Miracle3D.h"
#include <string>
#include <map>
#include <memory>

#define D3DFVF_MODELVERT (D3DFVF_XYZ|D3DFVF_NORMAL|D3DFVF_DIFFUSE|D3DFVF_TEX1)

struct ModelVertex
{
	float x, y, z;
	float nx, ny, nz;
	DWORD diffuse;
	float u, v;
};

struct ModelFace
{ 
	unsigned short face[3]; 
};
enum ModelLoaderErrorCode {
	MLEC_InvalidFile,
	MLEC_OK,
	MLEC_AlreadyLoaded
};

struct Miracle3DModel
{
	int type;
	std::vector<v_data> Verts;
	std::vector<uv> Maps;
	std::vector<vn> Normals;
	std::vector<face> Faces;
	

	std::string Name;
};

struct Miracle3DModelEntry {
	model_info ModelInfo;
	static_model_header sModelInfo;
	std::vector<Miracle3DModel> models;
	std::wstring textureName;
	IDirect3DTexture9* pTexture;

	std::unique_ptr<ModelVertex[]> vertexes;
	std::unique_ptr<ModelFace[]> faces;

	int numFaces;
	int numVerts;
};



class eModelLoader 
{
public:
	std::map<std::wstring, Miracle3DModelEntry> m_models;

	int LoadModel(std::wstring file);
	void ProcessModel(Miracle3DModelEntry& entry, std::wstring texturePath);

	void LoadAllModelTextures(IDirect3DDevice9* device);
};

extern eModelLoader modelLoader;

bool IsValidM3DFile(int id);