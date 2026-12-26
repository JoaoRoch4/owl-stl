// SPDX-License-Identifier: BSD-3-Clause

#include "owl/bake/gltf.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <rfl.hpp>
#include <rfl/json.hpp>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "gltfjson.h"
#include "owl/bake/files.h"
#include "owl/math/vec.h"
#include "owl/model/model.h"

namespace owl::bake {

namespace {

// glTF's componentType.
constexpr int kUShort = 5123;
constexpr int kUInt = 5125;
constexpr int kFloat = 5126;

std::unexpected<Error> failed(std::string why) {
  return std::unexpected(Error{.message = std::move(why)});
}

/** One of values by its place in the file; none if there is no such one. */
template <typename T>
const T* at(const std::vector<T>& values, int which) {
  return which >= 0 && std::cmp_less(which, values.size())
             ? &values[static_cast<std::size_t>(which)]
             : nullptr;
}

constexpr std::string_view typeOf(std::size_t wide) {
  constexpr std::array<std::string_view, 4> kTypes{"SCALAR", "VEC2", "VEC3",
                                                   "VEC4"};
  return kTypes.at(wide - 1);
}

}  // namespace

class Gltf::Reader {
 public:
  Reader(std::filesystem::path path, json::Root root, Bytes data)
      : path_(std::move(path)),
        root_(std::move(root)),
        data_(std::move(data)) {}

  [[nodiscard]] const json::Root& root() const { return root_; }
  [[nodiscard]] std::string name() const { return path_.string(); }

  /** Accessor which's numbers, wide of them each; empty if it isn't so. */
  template <typename T>
  [[nodiscard]] std::vector<T> numbers(int which, int type,
                                       std::size_t wide) const {
    const json::Accessor* accessor = at(root_.accessors, which);
    if (accessor == nullptr || accessor->componentType != type ||
        accessor->type != typeOf(wide)) {
      return {};
    }
    const json::BufferView* view = at(root_.bufferViews, accessor->bufferView);
    // Blender packs each accessor's numbers together.
    if (view == nullptr || view->byteStride != 0) return {};
    const auto size = static_cast<std::int64_t>(data_.size());
    const auto each = static_cast<std::int64_t>(wide * sizeof(T));
    // Each of them within the file first: their sum could wrap around.
    if (view->byteOffset < 0 || view->byteOffset > size ||
        accessor->byteOffset < 0 ||
        accessor->byteOffset > size - view->byteOffset) {
      return {};
    }
    const std::int64_t from = view->byteOffset + accessor->byteOffset;
    if (accessor->count < 0 || accessor->count > (size - from) / each) {
      return {};
    }
    std::vector<T> values(static_cast<std::size_t>(accessor->count) * wide);
    const auto to = std::as_writable_bytes(std::span(values));
    std::ranges::copy(
        std::span(data_).subspan(static_cast<std::size_t>(from), to.size()),
        to.begin());
    return values;
  }

  /** What a material's pictures are; the error names one it lacks. */
  [[nodiscard]] MaterialResult material(const json::Material& from) const {
    const json::Pbr& pbr = from.pbrMetallicRoughness;
    Material made{.color = picture(pbr.baseColorTexture),
                  .normal = picture(from.normalTexture),
                  .rough_metal = picture(pbr.metallicRoughnessTexture),
                  .rough = pbr.roughnessFactor,
                  .metal = pbr.metallicFactor};
    if (made.color.empty() || made.normal.empty() || made.rough_metal.empty()) {
      return failed(from.name +
                    ": it needs pictures of its color, its normals, and its "
                    "roughness or metalness");
    }
    return made;
  }

  /** The file of the picture a material's texture is; empty if none. */
  [[nodiscard]] Bytes picture(const json::TextureInfo& info) const {
    const json::Texture* texture = at(root_.textures, info.index);
    const json::File* image =
        texture == nullptr ? nullptr : at(root_.images, texture->source);
    if (image == nullptr || image->uri.empty()) return {};
    const std::filesystem::path file = path_.parent_path() / image->uri;
    std::filesystem::path exr = file;
    exr.replace_extension(".exr");
    std::error_code none;
    return readFile(std::filesystem::exists(exr, none) ? exr : file)
        .value_or(Bytes{});
  }

  /** Adds one of the mesh's primitives; what it lacks, or nothing. */
  [[nodiscard]] std::string add(Mesh& mesh, const json::Primitive& from) const;

 private:
  std::filesystem::path path_;
  json::Root root_;
  Bytes data_;
};

std::string Gltf::Reader::add(Mesh& mesh, const json::Primitive& from) const {
  const auto floats = [&](const char* name, std::size_t wide) {
    const auto found = from.attributes.find(name);
    return numbers<float>(found == from.attributes.end() ? -1 : found->second,
                          kFloat, wide);
  };
  const auto places = floats("POSITION", 3);
  const auto normal = floats("NORMAL", 3);
  const auto tangent = floats("TANGENT", 4);
  const auto uv = floats("TEXCOORD_0", 2);
  const std::size_t count = places.size() / 3;
  if (count == 0) return "no positions";
  if (normal.size() != places.size()) return "no normals";
  if (uv.size() != count * 2) return "no UVs";
  if (tangent.size() != count * 4) {
    return "no tangents: in Blender, add a Triangulate modifier and export "
           "with Data > Mesh > Tangents";
  }
  const auto first = static_cast<std::uint32_t>(mesh.corners.size());
  for (std::size_t i = 0; i < count; ++i) {
    const std::span p = std::span(places).subspan(i * 3, 3);
    const std::span n = std::span(normal).subspan(i * 3, 3);
    const std::span t = std::span(tangent).subspan(i * 4, 4);
    mesh.corners.push_back({.at = {p[0], p[1], p[2]},
                            .normal = {n[0], n[1], n[2]},
                            .tangent = {t[0], t[1], t[2]},
                            .side = t[3],
                            .uv = {uv[i * 2], uv[(i * 2) + 1]}});
  }

  static const json::Material kPlain;
  const json::Material* found = at(root_.materials, from.material);
  const json::Material& worn = found == nullptr ? kPlain : *found;
  const bool blends = worn.alphaMode == "BLEND";
  std::vector<std::uint32_t>& into = blends ? mesh.see_through : mesh.opaque;
  const std::size_t before = into.size();
  for (const auto index : numbers<std::uint16_t>(from.indices, kUShort, 1)) {
    into.push_back(first + index);
  }
  for (const auto index : numbers<std::uint32_t>(from.indices, kUInt, 1)) {
    into.push_back(first + index);
  }
  if (into.size() == before) return "no indices";
  if ((into.size() - before) % 3 != 0) return "its indices aren't triangles";
  if (std::ranges::max(std::span(into).subspan(before)) >=
      mesh.corners.size()) {
    return "a triangle on a corner it doesn't have";
  }
  if (blends) {
    mesh.see_through_color =
        picture(worn.pbrMetallicRoughness.baseColorTexture);
    return {};
  }
  auto dressed = material(worn);
  if (!dressed) return dressed.error().message;
  mesh.material = std::move(*dressed);
  return {};
}

Gltf::Gltf(std::unique_ptr<Reader> reader) : reader_(std::move(reader)) {}
Gltf::Gltf(Gltf&&) noexcept = default;
Gltf& Gltf::operator=(Gltf&&) noexcept = default;
Gltf::~Gltf() = default;

GltfResult Gltf::open(const std::filesystem::path& path) {
  const auto text = readFile(path);
  if (!text) return std::unexpected(text.error());
  // The same bytes, as the letters they are.
  std::string letters(text->size(), '\0');
  if (!text->empty()) {
    std::memcpy(letters.data(), text->data(), letters.size());
  }
  auto root = rfl::json::read<json::Root, rfl::DefaultIfMissing>(letters);
  if (!root)
    return failed(path.string() + ": its JSON: " + root.error().what());
  // A material alone has no numbers of its own.
  const json::File* bin = at(root.value().buffers, 0);
  Bytes data;
  if (bin != nullptr && !bin->uri.empty()) {
    auto read = readFile(path.parent_path() / bin->uri);
    if (!read) return std::unexpected(read.error());
    data = std::move(*read);
  }
  return Gltf(
      std::make_unique<Reader>(path, std::move(root.value()), std::move(data)));
}

MeshResult Gltf::mesh() const {
  const auto& meshes = reader_->root().meshes;
  if (meshes.size() != 1) {
    return failed(std::format("{}: {} meshes; join them into one",
                              reader_->name(), meshes.size()));
  }
  Mesh mesh;
  for (const json::Primitive& primitive : meshes.front().primitives) {
    if (const std::string lacks = reader_->add(mesh, primitive);
        !lacks.empty()) {
      return failed(reader_->name() + ": " + lacks);
    }
  }
  if (mesh.opaque.empty()) {
    return failed(reader_->name() + ": nothing solid in it");
  }
  return mesh;
}

MaterialResult Gltf::material() const {
  const json::Material* first = at(reader_->root().materials, 0);
  if (first == nullptr) return failed(reader_->name() + ": no material");
  return reader_->material(*first).transform_error([&](const Error& error) {
    return Error{.message = reader_->name() + ": " + error.message};
  });
}

}  // namespace owl::bake
