/***************************************************************************
                          gdlbyteswap.hpp  -  byte swapping of blocks of data
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#ifndef GDLBYTESWAP_HPP_
#define GDLBYTESWAP_HPP_

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace gdlswap {

constexpr std::size_t blockSize = 64 * 1024;

constexpr std::uint16_t swapped(std::uint16_t v) noexcept {
  return static_cast<std::uint16_t>((v >> 8) | (v << 8));
}

constexpr std::uint32_t swapped(std::uint32_t v) noexcept {
  return (v >> 24) | ((v >> 8) & 0x0000ff00U) | ((v << 8) & 0x00ff0000U) | (v << 24);
}

constexpr std::uint64_t swapped(std::uint64_t v) noexcept {
  const auto low = static_cast<std::uint32_t>(v);
  const auto high = static_cast<std::uint32_t>(v >> 32);
  return (static_cast<std::uint64_t>(swapped(low)) << 32) | swapped(high);
}

// Both buffers can contain unaligned words.
template<typename U>
inline void copyElements(char* dst, const char* src, std::size_t nBytes) noexcept {
  for (std::size_t i = 0; i < nBytes / sizeof(U); ++i) {
    U v;
    std::memcpy(&v, src + i * sizeof(U), sizeof(U));
    v = swapped(v);
    std::memcpy(dst + i * sizeof(U), &v, sizeof(U));
  }
}

// Copy complete words from src to dst, reversing each word.
template<std::size_t Width>
inline void copySwapped(char* dst, const char* src, std::size_t nBytes) noexcept {
  static_assert(Width == 2 || Width == 4 || Width == 8, "unsupported byte-swap width");
  static_assert(blockSize % Width == 0, "blocks must contain whole words");
  switch (Width) {
    case 2: copyElements<std::uint16_t>(dst, src, nBytes); break;
    case 4: copyElements<std::uint32_t>(dst, src, nBytes); break;
    case 8: copyElements<std::uint64_t>(dst, src, nBytes); break;
  }
}

} // namespace

#endif
