#include "eModelLoader.h"
#include "Common.h"
#include <fstream>
#include <d3dx9.h>
#include "eMapViewer.h"
#include <algorithm>

eModelLoader modelLoader;

int eModelLoader::LoadModel(std::wstring file)
{
	//std::wstring modelName = file.substr(file.find_last_of(L"\\") + 1);

	std::wstring modelName = file;
	std::wstring modelFolder = file.substr(0, file.find_last_of(L"\\") + 1);

	if (m_models.count(modelName))
		return MLEC_AlreadyLoaded;

	std::vector<m3d_section> Sections;
	std::ifstream pFile(file, std::ifstream::binary); 
	Miracle3DModelEntry modelEntry = {};


	if (!pFile.is_open())
	{
		ErrorBox("Failed to open model file \"%ws\"!", file.c_str());
		return MLEC_InvalidFile;
	}

	if (pFile.is_open())
	{
		//Log(L"Opening: " + wsplitString(InputPath, true));
		m3d_header m3d;
		pFile.read((char*)&m3d, sizeof(m3d_header));

		if (!(strncmp(m3d.header, "ecbnt,t", 7) == 0))
		{
			//ErrorBox("Input file is not a Miracle3D model!");
			return MLEC_InvalidFile;
		}

		if (!IsValidM3DFile(m3d.type))
		{
			//ErrorBox("Input file is not supported Miracle3D model!");
			return MLEC_InvalidFile;
		}


		if (!(m3d.version == 1))
		{
			//ErrorBox("Input file is using not supported version of Miracle3D model!");
			return MLEC_InvalidFile;
		}

		//ModelType = m3d.type;
		//std::wstring message = L"Model Type: ";
		//message += GetModelType(ModelType);
		//Log(message);

		if (m3d.type == M3D_MODEL_ANIMATED)
		{
			for (int i = 0; i < m3d.type - 1; i++)
			{
				m3d_section section;
				pFile.read((char*)&section, sizeof(m3d_section));
				Sections.push_back(section);
			}

			int endInfo[3];
			pFile.read((char*)&endInfo, sizeof(endInfo));

			for (int i = 0; i < Sections.size(); i++)
			{
				model_info info;
				if (Sections[i].type == MODEL_INFO_IDENT)
				{
					pFile.seekg(Sections[i].offset, pFile.beg);
					pFile.read((char*)&info, sizeof(model_info));

					modelEntry.ModelInfo = info;

					std::string str(info.textureName, strlen(info.textureName));
					std::wstring str2(str.begin(), str.end());
					modelEntry.textureName = str2;
				}
				if (Sections[i].type == GROUP_INFO_IDENT)
				{
					pFile.seekg(Sections[i].offset, pFile.beg);
					int amount = info.dummyObjects + info.normalObjects + info.skinnedObjects;
					std::vector<v_data> tmpVerts;
					std::vector<uv> tmpMaps;
					std::vector<vn> tmpNormals;
					std::vector<face> tmpFaces;
					std::vector<bone_link> tmpLinks;

					for (int a = 0; a < amount; a++)
					{
						Miracle3DModel model;
						group_info grp;
						pFile.read((char*)&grp, sizeof(group_info));
						model.Name = grp.name;
						model.type = grp.type;
						if (grp.type == GROUP_STATIC || grp.type == GROUP_DUMMY)
						{
							for (int x = 0; x < grp.verts; x++)
							{
								v_data vdat;
								v vert;
								pFile.read((char*)&vert, sizeof(v));
								vdat.vert = vert;
								vn norm;
								pFile.read((char*)&norm, sizeof(vn));
								uv map;
								pFile.read((char*)&map, sizeof(uv));

								tmpVerts.push_back(vdat);
								tmpMaps.push_back(map);
								tmpNormals.push_back(norm);

							}
							for (int x = 0; x < grp.faces; x++)
							{
								face f;
								pFile.read((char*)&f, sizeof(face));
								tmpFaces.push_back(f);

							}
							model.Faces = tmpFaces;
							model.Verts = tmpVerts;
							model.Normals = tmpNormals;
							model.Maps = tmpMaps;
							tmpFaces.clear();
							tmpVerts.clear();
							tmpNormals.clear();
							tmpMaps.clear();

							modelEntry.models.push_back(model);

						}
						else if (grp.type == GROUP_ANIMATED)
						{

							for (int x = 0; x < grp.verts; x++)
							{
								v_data vdat;
								v vert;
								pFile.read((char*)&vert, sizeof(v));
								vdat.vert = vert;
								vn norm;
								pFile.read((char*)&norm, sizeof(vn));
								uv map;
								pFile.read((char*)&map, sizeof(uv));

								short boneLinks;

								pFile.read((char*)&boneLinks, sizeof(short));
								if (boneLinks > 0)
								{

									for (int c = 0; c < boneLinks; c++)
									{
										bone_link link;
										pFile.read((char*)&link, sizeof(bone_link));
										tmpLinks.push_back(link);
									}

								}
								vdat.BoneLinks = tmpLinks;
								tmpVerts.push_back(vdat);
								tmpMaps.push_back(map);
								tmpNormals.push_back(norm);

								tmpLinks.clear();

							}
							for (int x = 0; x < grp.faces; x++)
							{
								face f;
								pFile.read((char*)&f, sizeof(face));
								tmpFaces.push_back(f);

							}
							model.Faces = tmpFaces;
							model.Verts = tmpVerts;
							model.Normals = tmpNormals;
							model.Maps = tmpMaps;
							tmpFaces.clear();
							tmpVerts.clear();
							tmpNormals.clear();
							tmpMaps.clear();
							modelEntry.models.push_back(model);
						}

						std::string str(grp.name, strlen(grp.name));
						std::wstring str2(str.length(), L' ');
						std::copy(str.begin(), str.end(), str2.begin());
						//wchar_t temp[256];
						//wsprintf(temp, L"Group (%s): Faces - %d Verts - %d", str2.c_str(), grp.faces, grp.verts);
						//Log(temp);
						//ComboBox_AddString(*hGroupBox, str2.c_str());

					}
				}
				if (Sections[i].type == BONE_INFO_IDENT)
				{
					// not needed for map viewer
					pFile.seekg(Sections[i].offset, pFile.beg);
					for (int a = 0; a < modelEntry.ModelInfo.boneAmount; a++)
					{
						bone_info bone;
						pFile.read((char*)&bone, sizeof(bone_info));
						//Skeleton.push_back(bone);
						//std::string str(bone.boneName, strlen(bone.boneName));
						//std::wstring str2(str.length(), L' ');
						//std::copy(str.begin(), str.end(), str2.begin());
						//wchar_t temp[256];
						//wsprintf(temp, L"Bone (%s): ID - %d Parent - %d", str2.c_str(), bone.boneID, bone.parentID);
						//Log(temp);
					}
				}
			}
		}
		else if (m3d.type == M3D_MODEL_STATIC)
		{
			for (int i = 0; i < m3d.type - 1; i++)
			{
				m3d_section section;
				pFile.read((char*)&section, sizeof(m3d_section));
				Sections.push_back(section);
			}
			int endInfo[3];
			pFile.read((char*)&endInfo, sizeof(endInfo));
			for (int i = 0; i < Sections.size(); i++)
			{

				if (Sections[i].type == MODEL_INFO_IDENT)
				{
					pFile.seekg(Sections[i].offset, pFile.beg);
					static_model_header minfo;
					pFile.read((char*)&minfo, sizeof(static_model_header));
					modelEntry.sModelInfo = minfo;
	
					//Log(L"Verts: " + std::to_wstring(sModelInfo.vertices));
					//Log(L"Faces: " + std::to_wstring(sModelInfo.faces));

					std::string str(modelEntry.sModelInfo.textName, strlen(modelEntry.sModelInfo.textName));
					std::wstring str2(str.begin(), str.end());
					modelEntry.textureName = str2;

				}

				if (Sections[i].type == VERTICES_IDENT)
				{
					pFile.seekg(Sections[i].offset, pFile.beg);

					std::vector<v_data> tmpVerts;
					std::vector<uv> tmpMaps;
					std::vector<vn> tmpNormals;
					std::vector<face> tmpFaces;
					std::vector<bone_link> tmpLinks;


					Miracle3DModel model;

					for (int x = 0; x < modelEntry.sModelInfo.vertices; x++)
					{
						v_data vdat;
						v vert;
						pFile.read((char*)&vert, sizeof(v));
						vdat.vert = vert;
						vn norm;
						pFile.read((char*)&norm, sizeof(vn));
						uv map;
						pFile.read((char*)&map, sizeof(uv));

						tmpVerts.push_back(vdat);
						tmpMaps.push_back(map);
						tmpNormals.push_back(norm);

					}
					for (int x = 0; x < modelEntry.sModelInfo.faces; x++)
					{
						face f;
						pFile.read((char*)&f, sizeof(face));
						tmpFaces.push_back(f);

					}
					model.Faces = tmpFaces;
					model.Verts = tmpVerts;
					model.Normals = tmpNormals;
					model.Maps = tmpMaps;
					tmpFaces.clear();
					tmpVerts.clear();
					tmpNormals.clear();
					tmpMaps.clear();

					modelEntry.models.push_back(model);
				}
			}
		}
	}

	ProcessModel(modelEntry, modelFolder + modelEntry.textureName);
	m_models.emplace(modelName, std::move(modelEntry));

	return MLEC_OK;
}

void eModelLoader::ProcessModel(Miracle3DModelEntry& entry, std::wstring texturePath)
{
	// generate render ready model
	IDirect3DDevice9* device = viewer.GetDevice();;

	int result = D3DXCreateTextureFromFile(viewer.GetDevice(), texturePath.c_str(), &entry.pTexture);
	//printf_s("Loading texture result %ws: %d\n", texturePath.c_str(),  result);
	int totalVerts = 0;
	int totalFaces = 0;
	for (unsigned int i = 0; i < entry.models.size(); i++)
	{
		totalVerts += entry.models[i].Verts.size();
		totalFaces += entry.models[i].Faces.size();
	}

	entry.vertexes = std::make_unique<ModelVertex[]>(totalVerts);
	entry.faces = std::make_unique<ModelFace[]>(totalFaces);


	int lastFace = 0;
	int lastVert = 0;

	for (unsigned int i = 0; i < entry.models.size(); i++)
	{
		for (unsigned int a = 0; a < entry.models[i].Verts.size(); a++)
		{
			ModelVertex& mv = entry.vertexes[lastVert + a];

			// swap zy instead of rotating model later
			mv.x = entry.models[i].Verts[a].vert.x;
			mv.y = entry.models[i].Verts[a].vert.z;
			mv.z = entry.models[i].Verts[a].vert.y;


			mv.nx = entry.models[i].Normals[a].norm[0];
			mv.ny = entry.models[i].Normals[a].norm[1];
			mv.nz = entry.models[i].Normals[a].norm[2];
			mv.u = entry.models[i].Maps[a].u;
			mv.v = entry.models[i].Maps[a].v;

			mv.diffuse = D3DCOLOR_XRGB(255, 255, 255);
		}

		for (unsigned int a = 0; a < entry.models[i].Faces.size(); a++)
		{
			face f = entry.models[i].Faces[a];

			ModelFace face = { f.face[0] + lastVert, f.face[1] + lastVert, f.face[2] + lastVert };

			entry.faces[lastFace + a] = face;
		}

		lastVert += entry.models[i].Verts.size();
		lastFace += entry.models[i].Faces.size();
	}

	entry.numFaces = totalFaces;
	entry.numVerts = totalVerts;

	// discard old
	for (unsigned int i = 0; i < entry.models.size(); i++)
	{
		entry.models[i].Faces.clear();
		entry.models[i].Verts.clear();
		entry.models[i].Maps.clear();
		entry.models[i].Normals.clear();

	}
}


void eModelLoader::LoadAllModelTextures(IDirect3DDevice9* device)
{
	for (auto& model : m_models)
	{
		std::wstring filePath = model.second.textureName;

		std::wstring extension = filePath.substr(filePath.find_last_of(L".") + 1);
		std::transform(extension.begin(), extension.end(), extension.begin(), tolower);
		if (extension == L"shader")
			viewer.LoadShader(filePath.c_str(), &model.second.pTexture);
		else
			D3DXCreateTextureFromFile(device, model.second.textureName.c_str(), &model.second.pTexture);
	}
}


bool IsValidM3DFile(int id)
{
	if (id == M3D_MODEL_STATIC || id == M3D_MODEL_ANIMATED)
		return true;
	else
		return false;
}