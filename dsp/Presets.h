/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (HARTERMIST) */
/* HARTERMIST's own programs (no Artemis presets are in it: their format is Dreadbox's and not published) */
#pragma once
#include "Params.h"

namespace hm
{
int numFactory();
const Program &factory(int i);                 /* INIT PATCH + three SIGNATURE sounds */
int numLegacy();                               /* the old bank (Programs/Legacy, MPC, tests) */
const Program &legacy(int i);
} // namespace hm
