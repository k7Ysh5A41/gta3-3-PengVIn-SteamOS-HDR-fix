// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#define LG_SLOTS 3
#define LG_WIDTH 1920
#define LG_HEIGHT 1080
#define LG_BYTES (4u*LG_WIDTH*LG_HEIGHT)
#if LG_WIDTH * 9 != LG_HEIGHT * 16
#error "The LG preview must stay 16:9"
#endif
#define LG_SOCKET "preview.sock"
#define DIRECT_SLOTS 8
