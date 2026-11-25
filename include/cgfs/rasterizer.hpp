#ifndef CGFS_RASTERIZER_HPP
#define CGFS_RASTERIZER_HPP

#include "cgfs/api.hpp"
#include "cgfs/color.hpp"
#include "cgfs/film.hpp"
#include "cgfs/line.hpp"

namespace cgfs {

/**
 * Draws a line.
 *
 * @param[in]  line  The line to draw.
 * @param[in]  color The color to draw with.
 * @param[out] film  The film to draw the line to.
 */
CGFS_API void draw_line(
    const Line<isize>& line,
    const Color& color,
    Film& film
) noexcept;

}

#endif
