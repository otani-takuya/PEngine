#include "ModelLoader.h"

#include <cassert>
#include <fstream>
#include <sstream>

// ==============================
// UVなしOBJ読み込み
// v//vn または v/vt/vn に対応
// 三角形・四角形などは三角形へ分割する
// ==============================
std::vector<VertexDataNoUV> ModelLoader::LoadObjectFileNoUV(
	const std::string& directoryPath,
	const std::string& filename
) {
	std::vector<VertexDataNoUV> vertices;
	std::vector<Vector4> positions;
	std::vector<Vector3> normals;

	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());

	std::string line;

	while (std::getline(file, line)) {
		std::istringstream s(line);
		std::string identifier;
		s >> identifier;

		if (identifier == "v") {
			Vector4 position{};
			s >> position.x >> position.y >> position.z;

			// 右手系から左手系へ変換
			position.x *= -1.0f;
			position.w = 1.0f;
			positions.push_back(position);
		}
		else if (identifier == "vn") {
			Vector3 normal{};
			s >> normal.x >> normal.y >> normal.z;

			// 右手系から左手系へ変換
			normal.x *= -1.0f;
			normals.push_back(normal);
		}
		else if (identifier == "f") {
			std::vector<VertexDataNoUV> faceVertices;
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
				assert(!normalIndexString.empty());

				const int32_t positionIndex = std::stoi(positionIndexString);
				const int32_t normalIndex = std::stoi(normalIndexString);

				auto ToArrayIndex = [](int32_t objIndex, size_t arraySize) -> size_t {
					if (objIndex > 0) {
						return static_cast<size_t>(objIndex - 1);
					}
					return static_cast<size_t>(static_cast<int64_t>(arraySize) + objIndex);
					};

				const size_t positionArrayIndex = ToArrayIndex(positionIndex, positions.size());
				const size_t normalArrayIndex = ToArrayIndex(normalIndex, normals.size());

				assert(positionArrayIndex < positions.size());
				assert(normalArrayIndex < normals.size());

				faceVertices.push_back({
					positions[positionArrayIndex],
					normals[normalArrayIndex]
					});
			}

			// 3頂点以上の面を三角形ファンへ変換する
			for (size_t i = 1; i + 1 < faceVertices.size(); ++i) {
				// 座標系変換に合わせて頂点順を反転
				vertices.push_back(faceVertices[i + 1]);
				vertices.push_back(faceVertices[i]);
				vertices.push_back(faceVertices[0]);
			}
		}
	}

	return vertices;
}
