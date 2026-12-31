// SPDX-License-Identifier: MIT

// settings.h: DS2_GuardParry.ini, read once at start-up into one struct

#pragma once

#include <stdint.h>
#include <wchar.h>

namespace gp {

/// how long each raise's window is
enum class ParryWindow : uint8_t {
    standard,  ///< by the raise animation, which follows the shield's or weapon's class
    extended,  ///< 7 frames for every raise
};

/// what the window does
enum class Mode : uint8_t {
    standard,  ///< it parries
    plus,      ///< it parries, and softens a block
    minus,     ///< it only softens a block
};

/// every setting, as read from the ini; the defaults are the shipped ini's
struct Settings {
    ParryWindow parry_window = ParryWindow::standard;  ///< [main] parry_window: how long the windows are
    bool lock = true;                                  ///< [main] lock: guard recovery
    Mode mode = Mode::standard;                        ///< [main] mode: what the window does
    int log = 1;                                       ///< [main] log: 0 none, 1 start-up and problems, 2 every window
};

/// what the ini holds that isn't one of a setting's values, as the log puts it; empty for a setting that's fine or
/// missing
struct UnknownValues {
    char parry_window[160] = {};  ///< for parry_window
    char mode[160] = {};          ///< for mode
};

/// the settings in the ini at path; anything missing or not a value keeps its default
Settings read_settings(const wchar_t *path, UnknownValues *unknown);

/// a setting's value as the ini writes it
const char *name(ParryWindow w);
/// a setting's value as the ini writes it
const char *name(Mode m);

}  // namespace gp
