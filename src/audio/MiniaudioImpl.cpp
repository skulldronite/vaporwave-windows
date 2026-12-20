// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
// The one translation unit that contains miniaudio's implementation.
// Keep decoder overs and precision intact until our own protection stage. The
// default MP3 backend otherwise clips/quantizes to s16 before converting to f32.
#define MA_DR_MP3_FLOAT_OUTPUT
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
