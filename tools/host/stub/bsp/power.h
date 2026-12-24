// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Host stand-in, see tools/host/build.sh.
#pragma once
#include "esp_err.h"
#include <stdbool.h>
static inline int bsp_power_set_usb_host_boost_enabled(bool b){return 0;}
