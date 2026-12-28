/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The filter envelope's reach: its amount knob's old law, and what the knob's upper half adds so that a closed filter opens
 * all the way (common/SwtdReach.h). In semitones. Sounds saved before are converted when they are loaded. */
#pragma once
#include "../common/SwtdReach.h"

/*                                      no envelope, span, step, old law: linear, squared, more at the end */
static const swtd_reach_t ENV_REACH = { 0.0f, 1000.0f, 1.0f, 29.4f, 54.6f, 42.0f };
