// SPDX-License-Identifier: BSD-3-Clause
// owl::bake, inside: glTF's JSON as types, for reflect-cpp to fill. Only what
// is read here; a field that isn't there keeps the value the format gives it.
#ifndef OWL_BAKE_GLTFJSON_H
#define OWL_BAKE_GLTFJSON_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace owl::bake::json {

struct TextureInfo {
  int index = -1;
};
struct Pbr {
  TextureInfo baseColorTexture;
  TextureInfo metallicRoughnessTexture;
  float roughnessFactor = 1;
  float metallicFactor = 1;
};
struct Material {
  std::string name;
  std::string alphaMode = "OPAQUE";
  TextureInfo normalTexture;
  Pbr pbrMetallicRoughness;
};
struct Texture {
  int source = -1;
};
/** A file beside the .gltf: a .bin or a picture. */
struct File {
  std::string uri;
};
struct Accessor {
  int bufferView = -1;
  std::int64_t byteOffset = 0;
  std::int64_t count = 0;
  int componentType = 0;
  std::string type;
};
struct BufferView {
  std::int64_t byteOffset = 0;
  int byteStride = 0;
};
struct Primitive {
  std::map<std::string, int> attributes;
  int indices = -1;
  int material = -1;
};
struct Mesh {
  std::vector<Primitive> primitives;
};
struct Root {
  std::vector<Accessor> accessors;
  std::vector<BufferView> bufferViews;
  std::vector<File> buffers;
  std::vector<File> images;
  std::vector<Texture> textures;
  std::vector<Material> materials;
  std::vector<Mesh> meshes;
};

}  // namespace owl::bake::json

#endif  // OWL_BAKE_GLTFJSON_H
