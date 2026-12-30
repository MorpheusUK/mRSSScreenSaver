// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 MorpheusUK. All Rights Reserved.
#pragma once
#include <cstdint>

namespace mrss
{
struct MotionRect
{
    float x = 0, y = 0, width = 0, height = 0;
};
struct PanZoomView
{
    MotionRect source, destination, clip;
};
// Interpolate bounded source-image focus boxes, independent of GPU state.
PanZoomView panZoomView(float imageWidth, float imageHeight, float viewportWidth, float viewportHeight,
                        bool fill, float progress, std::uint64_t sequence);
} // namespace mrss
