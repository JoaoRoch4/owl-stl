// SPDX-License-Identifier: BSD-3-Clause
// owl::texture, inside: RAII owners for the libktx's objects (the user,
// 2026-12-15: "Nas bibliotecas em C, faz um wrapper raii"), in the mould of
// owl::image's CHandle.
#ifndef OWL_TEXTURE_KHANDLE_H
#define OWL_TEXTURE_KHANDLE_H

#include <ktx.h>

#include <cstdlib>
#include <memory>

namespace owl::texture {

/** A deleter that frees with a function given at compile time: no pointer to
 * store, so a handle is one pointer wide. */
template <auto kFree>
struct FreeWith {
  template <typename T>
  void operator()(T* object) const noexcept {
    kFree(object);
  }
};

/** A ktxTexture2, destroyed with the library's own function. */
using Ktx2 = std::unique_ptr<ktxTexture2, FreeWith<ktxTexture2_Destroy>>;

/** A buffer the libktx allocated with malloc (ktxTexture_WriteToMemory). */
using KtxBytes = std::unique_ptr<ktx_uint8_t,
                                 FreeWith<[](ktx_uint8_t* bytes) noexcept {
                                   std::free(bytes);  // NOLINT(cppcoreguidelines-no-malloc): the libktx's malloc
                                 }>>;

}  // namespace owl::texture

#endif  // OWL_TEXTURE_KHANDLE_H
