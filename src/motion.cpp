// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 MorpheusUK. All Rights Reserved.
#include "mrss/motion.hpp"
#include <algorithm>
#include <cmath>

namespace mrss
{
PanZoomView panZoomView(float iw, float ih, float vw, float vh, bool fill, float progress,
                        std::uint64_t sequence)
{
    if (!(iw > 0 && ih > 0 && vw > 0 && vh > 0) || !std::isfinite(iw + ih + vw + vh))
        return {};
    const float base = fill ? (std::max)(vw / iw, vh / ih) : (std::min)(vw / iw, vh / ih);
    const MotionRect frame =
        fill ? MotionRect{0, 0, vw, vh}
             : MotionRect{(vw - iw * base) / 2, (vh - ih * base) / 2, iw * base, ih * base};
    // Restrict additional enlargement for photos already at/below screen resolution.
    const float endZoom = (std::clamp)(1 / base, 1.12f, 1.24f);
    const float direction = (sequence & 1) ? -1.f : 1.f;
    auto keyframe = [&](float zoom, float focus) {
        const float width = frame.width / (base * zoom), height = frame.height / (base * zoom);
        const float travel = (std::min)((iw - width) / 2, frame.width * .1f / (base * zoom));
        return MotionRect{(iw - width) / 2 + focus * travel * .85f, (ih - height) / 2, width, height};
    };
    const auto start = keyframe((sequence & 2) ? endZoom : 1.04f, -direction);
    const auto end = keyframe((sequence & 2) ? 1.04f : endZoom, direction);
    const float p = std::isfinite(progress) ? (std::clamp)(progress, 0.f, 1.f) : 0;
    const float ease = p * p * (3 - 2 * p);
    auto mix = [&](float a, float b) { return a + (b - a) * ease; };
    const MotionRect source{mix(start.x, end.x), mix(start.y, end.y), mix(start.width, end.width),
                            mix(start.height, end.height)};
    const float scale = frame.width / source.width;
    return {source, {frame.x - source.x * scale, frame.y - source.y * scale, iw * scale, ih * scale}, frame};
}
} // namespace mrss
