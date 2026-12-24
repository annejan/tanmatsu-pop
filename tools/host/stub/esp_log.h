// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// Host stand-in, see tools/host/build.sh.
#pragma once
#include <stdio.h>
#include "esp_err.h"
long long h_ms(void);
#define ESP_LOGI(t,f,...) fprintf(stderr,"[%lld] I %s: " f "\n",h_ms(),t,##__VA_ARGS__)
#define ESP_LOGW(t,f,...) fprintf(stderr,"[%lld] W %s: " f "\n",h_ms(),t,##__VA_ARGS__)
#define ESP_LOGE(t,f,...) fprintf(stderr,"[%lld] E %s: " f "\n",h_ms(),t,##__VA_ARGS__)
#define ESP_LOGD(t,f,...)
