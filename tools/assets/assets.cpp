// SPDX-License-Identifier: BSD-3-Clause

// owl-assets: what an app carries, made from what people make (the user,
// 2026-12-26: "Adicione esse modelo no owl3d", "Faz em c++"). README.md, in
// this folder, says how.
//
//   owl-assets model <model.gltf> <out/name>   name.owl3, all of it
//   owl-assets scene <file.blend> <out/name>   name.owl3, all of a .blend
//   owl-assets look <file.blend>               what is in it, and what isn't
//   owl-assets material <file.blend> <out/name> <relief>
//   owl-assets material <any.gltf> <out/name> <heights> <relief>
//                                              its first material's textures
//   owl-assets unpack <file> <out/name>        a .owl3's or .ktx2's pictures,
//   as
//                                              PNG, or EXR if name.exr
//
// Only textures: owl-textures.

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "owl/bake/files.h"
#include "owl/bake/maker.h"
#include "owl/bake/pictures.h"
#include "owl/model/fromblend.h"
#include "owl/model/model.h"
#include "owl/model/scene.h"

namespace {

using owl::bake::Done;
using owl::model::Bytes;
using owl::model::Error;
using owl::model::Model;
using owl::model::Pictures;

using Words = std::span<const std::string_view>;

/** Writes a file and says so. */
Done put(const std::string& path, std::span<const std::byte> bytes) {
  return owl::bake::writeFile(path, bytes).transform([&] {
    std::cout << path << ": " << bytes.size() / 1024 << " KiB\n";
  });
}

/** name_color, name_normal and name_arm, each through put. */
template <typename Put>
Done eachOf(const Pictures& pictures, const std::string& name, const Put& put) {
  return put(name + "_color", pictures.color)
      .and_then([&] { return put(name + "_normal", pictures.normal); })
      .and_then([&] { return put(name + "_arm", pictures.arm); });
}

Done makeModel(Words words) {
  return owl::bake::makeModel(words[0]).and_then([&](const Model& model) {
    std::cout << model.vertices.size() << " vertices, "
              << model.indices.size() / 3 << " triangles, "
              << model.skin.grid().away.size() << " distances\n";
    return put(std::string(words[1]) + ".owl3", model.bytes());
  });
}

/** What a scene has, and what of the .blend it couldn't. */
void tell(const owl::model::BlendMade& made) {
  const owl::model::Scene& scene = made.scene;
  std::cout << scene.things.size() << " things of " << scene.shapes.size()
            << " shapes, " << scene.triangles() << " triangles, "
            << scene.skins.size() << " materials, " << scene.textures.size()
            << " textures, " << scene.eyes.size() << " cameras\n";
  if (const auto box = scene.box()) {
    const auto size = box->half() * 2;
    std::cout << size.x << " x " << size.y << " x " << size.z
              << " units, y up\n";
  }
  for (const std::string& lack : made.lacks) {
    std::cout << "not in it: " << lack << '\n';
  }
}

Done makeScene(Words words) {
  return owl::bake::makeScene(words[0]).and_then(
      [&](const owl::model::BlendMade& made) {
        tell(made);
        return put(std::string(words[1]) + ".owl3", made.scene.bytes());
      });
}

Done look(Words words) {
  return owl::bake::outlineOf(words[0]).transform(&tell);
}

/** A relief, of a cube's face, which is 2 wide, as makeMaterial() takes it. */
owl::model::Result<float> reliefOf(std::string_view number) {
  float relief = 0;
  const auto [end, wrong] =
      std::from_chars(number.data(), number.data() + number.size(), relief);
  if (wrong != std::errc{} || end != number.data() + number.size()) {
    return std::unexpected(Error{.message = std::string(number) +
                                            ": a relief is a number, as 0.05"});
  }
  return relief / 2;
}

Done putAll(const Pictures& pictures, std::string_view name) {
  return eachOf(pictures, std::string(name),
                [](const std::string& to, const Bytes& ktx2) {
                  return put(to + ".ktx2", ktx2);
                });
}

Done makeMaterial(Words words) {
  return reliefOf(words[3])
      .and_then([&](float deep) {
        return owl::bake::makeMaterial(words[0], words[2], deep);
      })
      .and_then([&](const Pictures& made) { return putAll(made, words[1]); });
}

Done makeBlendMaterial(Words words) {
  return reliefOf(words[2])
      .and_then(
          [&](float deep) { return owl::bake::makeMaterial(words[0], deep); })
      .and_then([&](const Pictures& made) { return putAll(made, words[1]); });
}

Done unpack(Words words) {
  const auto file = owl::bake::readFile(words[0]);
  if (!file) return std::unexpected(file.error());
  std::string name(words[1]);
  const bool exr = name.ends_with(".exr");
  if (exr) name.resize(name.size() - 4);
  const auto one = [&](const std::string& to, const Bytes& ktx2) {
    const std::string path = to + (exr ? ".exr" : ".png");
    return (exr ? owl::bake::exrOf(ktx2) : owl::bake::pngOf(ktx2))
        .transform_error([&](const Error& error) {
          return Error{.message = std::string(words[0]) + ": " + error.message};
        })
        .and_then([&](const Bytes& made) { return put(path, made); });
  };
  if (!Model::looksLike(*file)) return one(name, *file);
  return Model::read(*file).and_then(
      [&](const Model& model) { return eachOf(model.pictures, name, one); });
}

struct Command {
  std::string_view name;
  std::string_view words; /**< What it takes. */
  std::size_t count;      /**< How many they are. */
  Done (*make)(Words words);
};
constexpr std::array kCommands{
    Command{.name = "model",
            .words = "<model.gltf> <out/name>",
            .count = 2,
            .make = &makeModel},
    Command{.name = "scene",
            .words = "<file.blend> <out/name>",
            .count = 2,
            .make = &makeScene},
    Command{.name = "look", .words = "<file.blend>", .count = 1, .make = &look},
    Command{.name = "material",
            .words = "<any.gltf> <out/name> <heights> <relief>",
            .count = 4,
            .make = &makeMaterial},
    Command{.name = "material",
            .words = "<file.blend> <out/name> <relief>",
            .count = 3,
            .make = &makeBlendMaterial},
    Command{.name = "unpack",
            .words = "<file.owl3 or .ktx2> <out/name or name.exr>",
            .count = 2,
            .make = &unpack}};

int run(Words words) {
  const auto command =
      std::ranges::find_if(kCommands, [&](const Command& known) {
        return words.size() == known.count + 1 && words[0] == known.name;
      });
  if (command == kCommands.end()) {
    for (const Command& known : kCommands) {
      std::cerr << "owl-assets " << known.name << ' ' << known.words << '\n';
    }
    return 2;
  }
  if (const Done done = command->make(words.subspan(1)); !done) {
    std::cerr << done.error().message << '\n';
    return 1;
  }
  return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    const std::span given(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> words(given.begin() + 1, given.end());
    return run(words);
  } catch (const std::exception& error) {  // Out of memory, most likely.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
