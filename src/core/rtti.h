// SPDX-License-Identifier: MIT

// rtti.h: finding a class's vtable by the class's name, in the run-time type information the compiler leaves in a
// 64-bit image
//
// for each class with a vtable, MSVC writes a type descriptor in .data that holds the class's decorated name, and an
// object locator in .rdata that holds the descriptor's RVA. the pointer just before the vtable leads to the locator.

#pragma once

#include <stdint.h>

namespace gp::rtti {

/// a class's vtable, or nullptr unless its name, its locator and its vtable each occur exactly once
/// @param base the image in memory
/// @param loaded_at the address the image's own pointers are relative to
/// @param name the class's decorated name, such as ".?AVPlayerActionCtrl@@"
uint64_t *vtable(uint8_t *base, uint64_t loaded_at, const char *name);

}  // namespace gp::rtti
