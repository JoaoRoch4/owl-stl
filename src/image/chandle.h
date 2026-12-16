// SPDX-License-Identifier: BSD-3-Clause
// owl::image, inside: RAII owners for the C libraries' objects (the user,
// 2026-12-15: "Nas bibliotecas em C, faz um wrapper raii").
#ifndef OWL_IMAGE_CHANDLE_H
#define OWL_IMAGE_CHANDLE_H

#include <memory>

namespace owl::image {

/** A deleter that frees with the library's own function, given at compile
 * time: no pointer to store, so a CHandle is one pointer wide. */
template <auto kFree>
struct FreeWith {
  template <typename T>
  void operator()(T* object) const noexcept {
    kFree(object);
  }
};

/**
 * A C library's object, freed by kFree when the handle goes:
 * `CHandle<avifDecoder, avifDecoderDestroy>`. Objects whose free takes
 * something else (libpng's pair of structs, libjpeg's struct by value) get a
 * small class of their own, like Decompress in jpeg.cpp.
 */
template <typename T, auto kFree>
using CHandle = std::unique_ptr<T, FreeWith<kFree>>;

}  // namespace owl::image

#endif  // OWL_IMAGE_CHANDLE_H
