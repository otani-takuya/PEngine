#include "ModelLoader.h"

#include <cassert>
#include <fstream>
#include <sstream>

// ==============================
// MTLファイル読み込み
// newmtlごとにMaterialを分割する
// ==============================
std::vector<MaterialData> ModelLoader::LoadMaterialTemplateFile(
	const std::string& directoryPath,
	const std::string& filename
) {
	std::vector<MaterialData> materials;

	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	MaterialData currentMaterial{};
	bool hasMaterial = false;

	std::string line;

	while (std::getline(file, line)) {
		std::istringstream s(line);

		std::string identifier;
		s >> identifier;

		if (identifier.empty() || identifier[0] == '#') {
			continue;
		}

		if (identifier == "newmtl") {
			if (hasMaterial) {
				materials.push_back(currentMaterial);
			}

			currentMaterial = MaterialData{};
			s >> currentMaterial.name;
			hasMaterial = true;
		}
		else if (identifier == "map_Kd") {
			std::string textureFilename;
			s >> textureFilename;

			currentMaterial.textureFilePath =
				directoryPath + "/" + textureFilename;
		}
	}

	if (hasMaterial) {
		materials.push_back(currentMaterial);
	}

	return materials;
}

// ==============================
// Material名から配列番号を検索
// ==============================
uint32_t ModelLoader::FindMaterialIndex(
	const ModelData& modelData,
	const std::string& materialName
) {
	for (
		uint32_t i = 0;
		i < static_cast<uint32_t>(modelData.materials.size());
		++i
		) {
		if (modelData.materials[i].name == materialName) {
			return i;
		}
	}

	return 0;
}
