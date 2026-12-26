// SPDX-License-Identifier: BSD-3-Clause

#include "nodes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "owl/blend/blendfile.h"
#include "owl/blend/blendscene.h"
#include "owl/math/vec.h"

namespace owl::blend::detail {

namespace {

/** Trees go round (a group in itself, a broken file): past so many nodes in a
 * row, there is nothing to find. */
constexpr int kDeepest = 64;

using Names = std::span<const std::string_view>;

/** A tree, and the node of the tree around it that it is the inside of. */
struct Level {
  BlendStruct tree;
  BlendStruct group;
};

/** A node's socket, and the way in to its tree. */
struct Wire {
  std::vector<Level> levels;
  BlendStruct node;
  BlendStruct socket;
  bool leaves = false; /**< Out of node; else into it, with nothing linked. */

  [[nodiscard]] double number(std::size_t which = 0) const {
    return socket.to("default_value").number("value", which);
  }
  [[nodiscard]] vec3 three() const {
    return {static_cast<float>(number(0)), static_cast<float>(number(1)),
            static_cast<float>(number(2))};
  }
  [[nodiscard]] bool is(std::string_view kind) const {
    return node.text("idname") == kind;
  }
};

BlendStruct socketOf(const BlendStruct& node, std::string_view side,
                     std::string_view field, std::string_view name) {
  for (const auto& socket : node.list(side)) {
    if (socket.text(field) == name) return socket;
  }
  return {};
}

BlendStruct nodeOf(const BlendStruct& tree, std::string_view kind) {
  BlendStruct made;
  constexpr int kInUse = 1 << 6;  // Of several outputs.
  for (const auto& node : tree.list("nodes")) {
    if (node.text("idname") != kind) continue;
    if (!made || (node.value<int>("flag") & kInUse) != 0) made = node;
  }
  return made;
}

/** What comes into an input: past reroutes, and in and out of groups. */
Wire follow(Wire wire) {
  for (int depth = 0; depth < kDeepest; ++depth) {
    BlendStruct link;
    for (const auto& one : wire.levels.back().tree.list("links")) {
      if (one.to("tosock") == wire.socket) link = one;
    }
    if (!link) return wire;
    wire.node = link.to("fromnode");
    wire.socket = link.to("fromsock");
    if (wire.is("NodeReroute")) {
      wire.socket = wire.node.to("inputs").to("first", "bNodeSocket");
    } else if (wire.is("ShaderNodeGroup")) {
      const auto inside = wire.node.to("id");
      const std::string name = wire.socket.text("identifier");
      wire.levels.push_back({.tree = inside, .group = wire.node});
      wire.node = nodeOf(inside, "NodeGroupOutput");
      wire.socket = socketOf(wire.node, "inputs", "identifier", name);
    } else if (wire.is("NodeGroupInput") && wire.levels.size() > 1) {
      const std::string name = wire.socket.text("identifier");
      wire.node = wire.levels.back().group;
      wire.levels.pop_back();
      wire.socket = socketOf(wire.node, "inputs", "identifier", name);
    } else {
      wire.leaves = true;
      return wire;
    }
  }
  return wire;
}

/** What comes into wire's node by the first of names it has: Blender renamed
 * some. A socket of nothing if it has none. */
Wire into(const Wire& wire, Names names) {
  Wire made{.levels = wire.levels, .node = wire.node, .socket = {}};
  for (const auto name : names) {
    made.socket = socketOf(wire.node, "inputs", "name", name);
    if (made.socket) return follow(std::move(made));
  }
  return made;
}
Wire into(const Wire& wire, std::string_view name) {
  return into(wire, Names(&name, 1));
}

std::vector<Wire> allInto(const Wire& wire) {
  std::vector<Wire> made;
  // What says how much of the others comes after them.
  std::vector<Wire> how_much;
  for (const auto& socket : wire.node.list("inputs")) {
    const std::string name = socket.text("name");
    auto one =
        follow({.levels = wire.levels, .node = wire.node, .socket = socket});
    (name == "Fac" || name == "Factor" ? how_much : made)
        .push_back(std::move(one));
  }
  std::ranges::move(how_much, std::back_inserter(made));
  return made;
}

/** The numbers a node makes of a picture's, each by its output's name. */
struct Output {
  std::string_view name;
  Channel channel;
};
constexpr auto kOutputs = std::to_array<Output>({
    {.name = "Red", .channel = Channel::kRed},
    {.name = "R", .channel = Channel::kRed},
    {.name = "X", .channel = Channel::kRed},
    {.name = "Green", .channel = Channel::kGreen},
    {.name = "G", .channel = Channel::kGreen},
    {.name = "Y", .channel = Channel::kGreen},
    {.name = "Blue", .channel = Channel::kBlue},
    {.name = "B", .channel = Channel::kBlue},
    {.name = "Z", .channel = Channel::kBlue},
    {.name = "Alpha", .channel = Channel::kAlpha},
});
std::optional<Channel> channelOf(const BlendStruct& socket) {
  const auto found =
      std::ranges::find(kOutputs, socket.text("name"), &Output::name);
  return found == kOutputs.end() ? std::nullopt : std::optional(found->channel);
}

/** Where a picture is laid, by what comes into its Vector. */
void lay(Painted& painted, const Wire& vector) {
  Wire by = vector;
  if (by.leaves && by.is("ShaderNodeMapping")) {
    const vec3 move = into(by, "Location").three();
    const vec3 turn = into(by, "Rotation").three();
    const vec3 scale = into(by, "Scale").three();
    painted.scale = {scale.x, scale.y};
    painted.turn = turn.z;
    painted.move = {move.x, move.y};
    // "Texture" is the way back from where "Point" goes.
    constexpr int kTexture = 1;
    if (by.node.value<int>("custom1") == kTexture && scale.x != 0 &&
        scale.y != 0) {
      painted.scale = {1 / scale.x, 1 / scale.y};
      painted.turn = -turn.z;
      painted.move = {};
      const vec2 back = painted.of({-move.x, -move.y});
      painted.move = back;
    }
    by = into(by, "Vector");
  }
  if (by.leaves && by.is("ShaderNodeUVMap")) {
    painted.uvs = by.node.to("storage").text("uv_map");
  }
}

class Reader {
 public:
  explicit Reader(const PictureOf& picture) : picture_(picture) {}

  /** The first picture that comes into there, whatever is done to it on the
   * way; one in the screen's curve before the others, if color. */
  std::optional<Painted> painted(const Wire& wire, bool color) {
    std::vector<Met> met;
    int left = kMost;
    gather(wire, met, left);
    if (met.empty()) return std::nullopt;
    const auto found = std::ranges::find(met, true, &Met::color);
    return color && found != met.end() ? found->painted : met.front().painted;
  }

  Tint tint(const Wire& wire, vec3 absent) {
    Tint made{.value = absent, .painted = painted(wire, true)};
    if (made.painted) {
      made.value = {1, 1, 1};
    } else if (wire.socket && (!wire.leaves || wire.is("ShaderNodeRGB"))) {
      made.value = wire.three();
    }
    return made;
  }

  Amount amount(const Wire& wire, float absent) {
    Amount made{.value = absent, .painted = painted(wire, false)};
    if (made.painted) {
      made.value = 1;
    } else if (wire.socket && (!wire.leaves || wire.is("ShaderNodeValue"))) {
      made.value = static_cast<float>(wire.number());
    }
    return made;
  }

  void normals(const Wire& wire, Material& into_it) {
    if (!wire.leaves) return;
    if (wire.is("ShaderNodeNormalMap")) {
      into_it.normal = painted(into(wire, "Color"), false);
      into_it.bumps = static_cast<float>(into(wire, "Strength").number());
    } else if (wire.is("ShaderNodeBump")) {
      into_it.height = painted(into(wire, "Height"), false);
      normals(into(wire, "Normal"), into_it);
    }
  }

  /** Reads the shader that comes there into made; false if it is none that is
   * known here. */
  bool shader(const Wire& wire, Material& made, int depth = 0);

 private:
  struct Met {
    Painted painted;
    bool color;
  };
  /** A tree may come to a node by many ways, each looked into again. */
  static constexpr int kMost = 4096;

  void gather(const Wire& wire, std::vector<Met>& met, int& left) {
    if (!wire.leaves || --left < 0) return;
    const auto channel = channelOf(wire.socket);
    if (wire.is("ShaderNodeTexImage") || wire.is("ShaderNodeTexEnvironment")) {
      const auto image = wire.node.to("id");
      if (!image) return;
      Painted made{.picture = picture_(image),
                   .channel = channel.value_or(Channel::kRed)};
      lay(made, into(wire, "Vector"));
      met.push_back({.painted = std::move(made), .color = isColor(image)});
      return;
    }
    const std::size_t before = met.size();
    for (const auto& one : allInto(wire)) gather(one, met, left);
    for (auto& [painted, color] : met | std::views::drop(before)) {
      if (channel) painted.channel = *channel;
      if (wire.is("ShaderNodeInvert")) painted.flipped = !painted.flipped;
    }
  }

  const PictureOf& picture_;
};

using Read = void (*)(Reader& reader, const Wire& wire, Material& made);
struct Shader {
  std::string_view kind;
  Read read;
};

void principled(Reader& reader, const Wire& wire, Material& made) {
  made.color = reader.tint(into(wire, "Base Color"), made.color.value);
  made.roughness = reader.amount(into(wire, "Roughness"), 0.5F);
  made.metalness = reader.amount(into(wire, "Metallic"), 0);
  made.opacity = reader.amount(into(wire, "Alpha"), 1);
  constexpr std::array<std::string_view, 2> kGlass{"Transmission Weight",
                                                   "Transmission"};
  made.glass = reader.amount(into(wire, kGlass), 0);
  constexpr std::array<std::string_view, 2> kGlow{"Emission Color", "Emission"};
  made.glow = reader.tint(into(wire, kGlow), {});
  const auto strength = into(wire, "Emission Strength");
  // Before 2.91 there was only the color.
  made.glows = strength.socket ? static_cast<float>(strength.number()) : 1.0F;
}
void diffuse(Reader& reader, const Wire& wire, Material& made) {
  made.color = reader.tint(into(wire, "Color"), made.color.value);
  made.roughness = {.value = 1, .painted = {}};
}
void glossy(Reader& reader, const Wire& wire, Material& made) {
  made.color = reader.tint(into(wire, "Color"), made.color.value);
  made.roughness = reader.amount(into(wire, "Roughness"), 0.5F);
  made.metalness = {.value = 1, .painted = {}};
}
void glass(Reader& reader, const Wire& wire, Material& made) {
  made.color = reader.tint(into(wire, "Color"), made.color.value);
  made.roughness = reader.amount(into(wire, "Roughness"), 0);
  made.glass = {.value = 1, .painted = {}};
}
void glowing(Reader& reader, const Wire& wire, Material& made) {
  made.color = {};
  made.glow = reader.tint(into(wire, "Color"), {1, 1, 1});
  made.glows = static_cast<float>(into(wire, "Strength").number());
}
void clear(Reader& /*reader*/, const Wire& /*wire*/, Material& made) {
  made.opacity = {.value = 0, .painted = {}};
}

constexpr auto kShaders = std::to_array<Shader>({
    {.kind = "ShaderNodeBsdfPrincipled", .read = &principled},
    {.kind = "ShaderNodeBsdfDiffuse", .read = &diffuse},
    {.kind = "ShaderNodeBsdfTranslucent", .read = &diffuse},
    {.kind = "ShaderNodeBsdfSheen", .read = &diffuse},
    {.kind = "ShaderNodeSubsurfaceScattering", .read = &diffuse},
    {.kind = "ShaderNodeBsdfGlossy", .read = &glossy},
    {.kind = "ShaderNodeBsdfAnisotropic", .read = &glossy},
    {.kind = "ShaderNodeBsdfMetallic", .read = &glossy},
    {.kind = "ShaderNodeBsdfGlass", .read = &glass},
    {.kind = "ShaderNodeBsdfRefraction", .read = &glass},
    {.kind = "ShaderNodeEmission", .read = &glowing},
    {.kind = "ShaderNodeBsdfTransparent", .read = &clear},
});

bool Reader::shader(const Wire& wire, Material& made, int depth) {
  if (!wire.leaves || depth > kDeepest) return false;
  if (wire.is("ShaderNodeMixShader") || wire.is("ShaderNodeAddShader")) {
    const auto parts = allInto(wire);
    if (parts.size() < 2) return false;
    const auto see_through = [](const Wire& one) {
      return one.leaves && one.is("ShaderNodeBsdfTransparent");
    };
    // Cut out by a picture, as a leaf: mixed with what lets all through.
    if (parts.size() == 3 && see_through(parts[0]) != see_through(parts[1])) {
      const bool first = see_through(parts[0]);
      if (!shader(first ? parts[1] : parts[0], made, depth + 1)) return false;
      made.opacity = amount(parts[2], 1);
      if (!first) {
        made.opacity.value = made.opacity.painted ? 1 : 1 - made.opacity.value;
        if (made.opacity.painted) {
          made.opacity.painted->flipped = !made.opacity.painted->flipped;
        }
      }
      return true;
    }
    return shader(parts[0], made, depth + 1) ||
           shader(parts[1], made, depth + 1);
  }
  const auto found =
      std::ranges::find(kShaders, wire.node.text("idname"), &Shader::kind);
  if (found == kShaders.end()) return false;
  found->read(*this, wire, made);
  normals(into(wire, "Normal"), made);
  return true;
}

}  // namespace

bool isColor(const BlendStruct& image) {
  return image.to("colorspace_settings").text("name").contains("sRGB");
}

Material readMaterial(const BlendStruct& material, const PictureOf& picture) {
  Material made{.name = material.name()};
  made.color.value = {material.value<float>("r"), material.value<float>("g"),
                      material.value<float>("b")};
  made.roughness.value = material.value<float>("roughness", 0, 0.5F);
  made.metalness.value = material.value<float>("metallic");
  constexpr int kCullsBack = 1 << 2;
  made.one_sided = (material.value<int>("blend_flag") & kCullsBack) != 0;
  const auto tree = material.to("nodetree");
  // Since 5.0 they all use their nodes.
  if (!tree || (material.has("use_nodes") &&
                material.value<int>("use_nodes", 0, 1) == 0)) {
    return made;
  }
  const Wire output{.levels = {{.tree = tree, .group = {}}},
                    .node = nodeOf(tree, "ShaderNodeOutputMaterial"),
                    .socket = {}};
  Reader reader(picture);
  reader.shader(into(output, "Surface"), made);
  if (!made.height) {
    const auto moved = into(output, "Displacement");
    if (moved.leaves && moved.is("ShaderNodeDisplacement")) {
      made.height = reader.painted(into(moved, "Height"), false);
    }
  }
  return made;
}

World readWorld(const BlendStruct& world, const PictureOf& picture) {
  World made{.color = {world.value<float>("horr"), world.value<float>("horg"),
                       world.value<float>("horb")}};
  const auto tree = world.to("nodetree");
  if (!tree) return made;
  const Wire output{.levels = {{.tree = tree, .group = {}}},
                    .node = nodeOf(tree, "ShaderNodeOutputWorld"),
                    .socket = {}};
  Reader reader(picture);
  Wire surface = into(output, "Surface");
  for (int depth = 0; depth < kDeepest && surface.leaves; ++depth) {
    if (surface.is("ShaderNodeBackground")) {
      const auto color = reader.tint(into(surface, "Color"), made.color);
      made.color = color.value;
      made.strength = static_cast<float>(into(surface, "Strength").number());
      if (color.painted) made.picture = color.painted->picture;
      return made;
    }
    const auto parts = allInto(surface);
    if (parts.empty()) return made;
    surface = parts.front();
  }
  return made;
}

}  // namespace owl::blend::detail
