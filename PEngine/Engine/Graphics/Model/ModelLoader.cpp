#include "ModelLoader.h"

#include <cassert>
#include <fstream>
#include <sstream>
#include <utility>

ModelData ModelLoader::LoadObjectFile(
	const std::string& directoryPath,
	const std::string& filename
) {
	ModelData modelData;

	std::vector<Vector4> positions;
	std::vector<Vector3> normals;
	std::vector<Vector2> texcoords;

	MeshData currentMesh;
	bool hasCurrentMesh = false;
	std::string currentMaterialName;

	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	auto ToArrayIndex = [](int32_t objIndex, size_t arraySize) -> size_t {
		if (objIndex > 0) {
			return static_cast<size_t>(objIndex - 1);
		}

		return static_cast<size_t>(
			static_cast<int64_t>(arraySize) + objIndex
			);
		};

	auto PushCurrentMesh = [&]() {
		if (hasCurrentMesh && !currentMesh.vertices.empty()) {
			if (currentMesh.materialName.empty()) {
				currentMesh.materialName = currentMaterialName;
			}

			modelData.meshes.push_back(std::move(currentMesh));
			currentMesh = MeshData{};
		}
		};

	std::string line;

	while (std::getline(file, line)) {
		std::istringstream s(line);

		std::string identifier;
		s >> identifier;

		if (identifier.empty() || identifier[0] == '#') {
			continue;
		}

		if (identifier == "o" || identifier == "g") {
			PushCurrentMesh();

			currentMesh = MeshData{};
			s >> currentMesh.name;

			if (currentMesh.name.empty()) {
				currentMesh.name =
					"Mesh" + std::to_string(modelData.meshes.size());
			}

			currentMaterialName.clear();
			hasCurrentMesh = true;
		}
		else if (identifier == "usemtl") {
			std::string nextMaterialName;
			s >> nextMaterialName;

			// 同じo/gの途中でMaterialが変わるケースにも対応
			if (
				hasCurrentMesh &&
				!currentMesh.vertices.empty() &&
				currentMesh.materialName != nextMaterialName
				) {
				const std::string meshName = currentMesh.name;
				PushCurrentMesh();

				currentMesh = MeshData{};
				currentMesh.name =
					meshName + "_Material" +
					std::to_string(modelData.meshes.size());
				hasCurrentMesh = true;
			}

			currentMaterialName = nextMaterialName;
			currentMesh.materialName = currentMaterialName;
		}
		else if (identifier == "v") {
			Vector4 position{};
			s >> position.x >> position.y >> position.z;

			position.x *= -1.0f;
			position.w = 1.0f;
			positions.push_back(position);
		}
		else if (identifier == "vt") {
			Vector2 texcoord{};
			s >> texcoord.x >> texcoord.y;

			texcoord.y = 1.0f - texcoord.y;
			texcoords.push_back(texcoord);
		}
		else if (identifier == "vn") {
			Vector3 normal{};
			s >> normal.x >> normal.y >> normal.z;

			normal.x *= -1.0f;
			normals.push_back(normal);
		}
		else if (identifier == "f") {
			if (!hasCurrentMesh) {
				currentMesh = MeshData{};
				currentMesh.name = "DefaultMesh";
				currentMesh.materialName = currentMaterialName;
				hasCurrentMesh = true;
			}

			std::vector<VertexData> faceVertices;
			std::string vertexDefinition;

			while (s >> vertexDefinition) {
				std::istringstream vertexStream(vertexDefinition);

				std::string positionIndexString;
				std::string texcoordIndexString;
				std::string normalIndexString;

				std::getline(vertexStream, positionIndexString, '/');
				std::getline(vertexStream, texcoordIndexString, '/');
				std::getline(vertexStream, normalIndexString, '/');

				assert(!positionIndexString.empty());

				const int32_t positionIndex =
					std::stoi(positionIndexString);

				const size_t positionArrayIndex =
					ToArrayIndex(positionIndex, positions.size());

				assert(positionArrayIndex < positions.size());

				Vector2 texcoord{ 0.0f, 0.0f };
				Vector3 normal{ 0.0f, 1.0f, 0.0f };

				if (!texcoordIndexString.empty()) {
					const int32_t texcoordIndex =
						std::stoi(texcoordIndexString);

					const size_t texcoordArrayIndex =
						ToArrayIndex(texcoordIndex, texcoords.size());

					assert(texcoordArrayIndex < texcoords.size());
					texcoord = texcoords[texcoordArrayIndex];
				}

				if (!normalIndexString.empty()) {
					const int32_t normalIndex =
						std::stoi(normalIndexString);

					const size_t normalArrayIndex =
						ToArrayIndex(normalIndex, normals.size());

					assert(normalArrayIndex < normals.size());
					normal = normals[normalArrayIndex];
				}

				faceVertices.push_back({
					positions[positionArrayIndex],
					texcoord,
					normal
					});
			}

			for (
				size_t i = 1;
				i + 1 < faceVertices.size();
				++i
				) {
				const VertexData triangle[3] = {
					faceVertices[i + 1],
					faceVertices[i],
					faceVertices[0]
				};

				for (const VertexData& vertex : triangle) {
					currentMesh.vertices.push_back(vertex);
					modelData.vertices.push_back(vertex);
				}
			}
		}
		else if (identifier == "mtllib") {
			std::string materialFilename;
			s >> materialFilename;

			modelData.materials =
				LoadMaterialTemplateFile(
					directoryPath,
					materialFilename
				);
		}
	}

	PushCurrentMesh();

	for (MeshData& mesh : modelData.meshes) {
		mesh.materialIndex =
			FindMaterialIndex(
				modelData,
				mesh.materialName
			);
	}

	// 従来の単一Material参照との互換性を維持
	if (!modelData.materials.empty()) {
		modelData.material = modelData.materials.front();
	}

	return modelData;
}
