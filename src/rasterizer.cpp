#include <cmath>
#include <generator>
#include <utility>
#include "cgfs/rasterizer.hpp"

namespace cgfs {

/**
 * @brief Returns a sequence of interpolated values between two points.
 *
 * @param[in] i0 The first value of the independent variable.
 * @param[in] d0 The first value of the dependent variable.
 * @param[in] i1 The last value of the independent variable.
 * @param[in] d1 The last value of the dependent variable.
 * @return A sequence of pairs, containing the interpolated values of the
 * independent and dependent variables.
 */
static std::generator<std::pair<isize, f32>> interpolate(
    isize i0,
    isize d0,
    isize i1,
    isize d1
) noexcept {
    if (i0 == i1) {
        co_yield { i0, d0 };
        co_return;
    }
    f32 m = static_cast<f32>(d1 - d0) / static_cast<f32>(i1 - i0);
    f32 d = static_cast<f32>(d0);
    for (isize i = i0; i <= i1; i++) {
        co_yield { i, d };
        d += m;
    }
}

CGFS_API void draw_line(
    const Line<isize>& line,
    const Color& color,
    Film& film
) noexcept {
    auto [first, last] = line;
    const auto& [x0, y0] = first;
    const auto& [x1, y1] = last;
    if (std::abs(x1 - x0) > std::abs(y1 - y0)) {
        if (x0 > x1) {
            std::swap(first, last);
        }
        for (const auto& [x, y] : interpolate(x0, y0, x1, y1)) {
            Vec2<isize> pos = { .x = x, .y = static_cast<isize>(y) };
            film.add_sample(pos, color);
        }
    }
    else {
        if (y0 > y1) {
            std::swap(first, last);
        }
        for (const auto& [y, x] : interpolate(y0, x0, y1, x1)) {
            Vec2<isize> pos = { .x = static_cast<isize>(x), .y = y };
            film.add_sample(pos, color);
        }
    }
}

}
