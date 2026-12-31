// SPDX-License-Identifier: MIT

// utf8.h: wide text (a path, a setting's value) as the log takes it
//
// the log's lines are formatted by printf, whose %ls gives up on the whole line at a character outside ASCII, and a
// player's folders may well hold one.

#pragma once

#include <windows.h>

namespace gp {

/// a wide string in UTF-8, for a log line's %s
struct Utf8 {
    char text[3 * 1024 + 1];  ///< the text, or "?" for one of more than 1,024 characters
    explicit Utf8(const wchar_t *wide) {
        if (!WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, sizeof text, nullptr, nullptr)) text[0] = '?', text[1] = 0;
    }
};

}  // namespace gp
