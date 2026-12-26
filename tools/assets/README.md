# owl-assets and owl-textures

What an app carries is made here, on a computer, and committed: neither the
phone nor the cloud needs any of this. No Qt (the user, 2026-12-26: "reescreve
sem a biblioteca do Qt").

```sh
cmake -S . -B build -G Ninja -DOWL_VKL=ON -DOWL_IMAGE=ON -DOWL_IMAGE_EXR=ON \
  -DOWL_TEXTURE=ON -DOWL_MODEL=ON -DOWL_BAKE=ON -DOWL_ASSETS=ON
cmake --build build --target owl-assets owl-textures
```

It needs libjpeg, libpng, OpenEXR, the libktx and reflect-cpp. An app that
builds owl-stl from source can switch it on in its own build, as the Owl 3D's
`OWL3D_TOOLS`.

| Command | What it makes |
|---|---|
| `owl-textures <picture>... [-o <folder>] [--light \| --float]` | Only textures: each `.jpg`, `.png` or `.exr` as a `.ktx2` in ASTC 8x8, with its smaller levels. `--light`: the EXR is colors in linear light. `--float`: the EXR whole, in half floats, for a sky's light (32 times the memory) |
| `owl-assets model <model.gltf> <out/name>` | `name.owl3`: the triangles, the textures and what things land on, in one file |
| `owl-assets scene <file.blend> <out/name>` | `name.owl3` with all of a `.blend`: its things in their places, materials, textures and cameras. Without Blender |
| `owl-assets look <file.blend>` | Only what is in it (triangles, materials, size) and what this can't read, at once |
| `owl-assets material <file.blend> <out/name> <relief>` | A material's three textures, no larger than 2048: Poly Haven's `.blend` as it comes, unzipped |
| `owl-assets material <any.gltf> <out/name> <heights.png> <relief>` | The same from a glTF |
| `owl-assets unpack <file.owl3 or .ktx2> <out/name>` | Its pictures as PNG again, or as EXR if the name ends in `.exr` |

To look at a texture: `owl-ktx2-view` (`tools/ktx2-view`).

## Pictures in EXR

Take them in EXR where there is one (the user, 2026-12-26: "é para usar EXR").
Poly Haven's JPEGs lose much of the normals: out of the ukulele's, ASTC 8x8 is
2.6° off on average, and out of the EXR, 1.2°. A glTF can't name an EXR, so the
tool reads the one of the same name beside each picture: put
`Ukulele_01_nor_gl_2k.exr` next to `Ukulele_01_nor_gl_2k.jpg`.

Its numbers are taken as they are, the colors' too: Poly Haven's are already in
the screen's curve, the same as the JPEG's. An EXR may also have what the JPEG
can't, how see-through the glass is.

## A .blend as it is

`owl-assets scene` reads Blender's file itself (`owl::blend`), saved by any
version from 2.9 on. The pictures may be packed in it (File > External Data >
Pack Resources) or beside it, where it says they are.

What only Blender works out isn't in the result, and it says so: most modifiers,
curves, text, objects of another file, lights that are no sun. Object > Convert
> Mesh, in Blender, makes a plain mesh of the first ones.

## From Blender, one model

The tool reads a glTF of one mesh, with normals, tangents, UVs and pictures.

1. Join the objects into one mesh (Ctrl+J).
2. Add a **Triangulate** modifier: without it Blender writes no tangents for
   faces of more than four corners.
3. File > Export > glTF 2.0, with format **glTF Separate**, **Apply
   Modifiers** and **Data > Mesh > Tangents**.

A model is put in the middle of the world and made 3.2 units long (a cube
is 2 wide). What its material says is see-through (`alphaMode` `BLEND`) is drawn
last, and casts no shadow. How opaque it is comes from
the color's alpha; with a JPEG, which has none, it is made 18 %.

## A .owl3's bytes: a model

Numbers are little-endian, and the parts follow each other with nothing between
them.

| Part | What it has |
|---|---|
| Header, 64 bytes | `OWL3`; version 1; how many vertices, indices and opaque indices; the grid's points along x, y and z, its first point and its cell; `reach`; the bytes of each of the three pictures |
| Vertices | 20 bytes each (`owl::pbr::Vertex`) |
| Indices | 32 bits each |
| Distances | 16 bits each, in 32767ths of `reach`, by z, then y, then x |
| Pictures | Three KTX2 files whole: color, normals, and occlusion with roughness and metalness |

## A scene's

The same `OWL3`, then version 2 and the scene's lists, field by field
(`src/model/scene.cpp`): shapes, textures, materials, things, cameras, suns, and
the surface things land on, if it was worked out.
A list is its count and its items; a text, its length and its letters.

## In C++

| Header | What it has |
|---|---|
| `owl/math/vec.h` | `vec2`, `vec3`, `arr2` and `arr3` |
| `owl/model/model.h`, `solid.h` | `Model`, the file (`read()`, `bytes()`), and `Solid`, the surface things land on: all an app needs |
| `owl/model/scene.h`, `fromblend.h` | `Scene`, many things in one file, and `sceneOf()`, a `.blend` as one: an app can open a `.blend` with it |
| `owl/bake/gltf.h` | `Gltf`, `Mesh`, `Material` |
| `owl/model/tree.h` | `Tree`, which finds triangles fast, and the distances around them |
| `owl/bake/tree.h`, `bake.h` | A glTF's triangles; the ambient occlusion, of a mesh by rays and of a wall by its heights |
| `owl/bake/pictures.h` | JPEG, PNG and EXR made KTX2, and back |
| `owl/bake/maker.h` | `makeModel()`, `makeScene()` and `makeMaterial()`: all of it at once |

The tests are the Owl 3D's (`tst_assets`, `tst_model`, `tst_exr`).
