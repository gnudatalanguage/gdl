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

// size of the blocks used for I/O, in bytes (a multiple of all element sizes)
const std::size_t BLOCK = 65536;

inline uint16_t swapped(uint16_t v) { return (uint16_t) ((v >> 8) | (v << 8)); }

inline uint32_t swapped(uint32_t v) {
  return (v >> 24) | ((v >> 8) & 0x0000ff00U) | ((v << 8) & 0x00ff0000U) | (v << 24);
}

inline uint64_t swapped(uint64_t v) {
  return ((uint64_t) swapped((uint32_t) v) << 32) | swapped((uint32_t) (v >> 32));
}

// memcpy: no alignment or aliasing problem, and no cost once optimized
template<typename U>
inline void copyElements(char* dst, const char* src, std::size_t nBytes) {
  for (std::size_t i = 0; i + sizeof (U) <= nBytes; i += sizeof (U)) {
    U v;
    std::memcpy(&v, src + i, sizeof (U));
    v = swapped(v);
    std::memcpy(dst + i, &v, sizeof (U));
  }
}

// Copy nBytes from src to dst and reverse the bytes of each element of elSize (2, 4 or 8) bytes.
// src and dst must be the same or not overlap. An incomplete last element is not copied.
inline void copySwapped(char* dst, const char* src, std::size_t nBytes, std::size_t elSize) {
  switch (elSize) {
    case 2: copyElements<uint16_t>(dst, src, nBytes); break;
    case 4: copyElements<uint32_t>(dst, src, nBytes); break;
    case 8: copyElements<uint64_t>(dst, src, nBytes); break;
  }
}

} // namespace

#endif
