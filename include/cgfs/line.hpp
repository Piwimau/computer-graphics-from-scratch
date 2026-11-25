#ifndef CGFS_LINE_HPP
#define CGFS_LINE_HPP

#include <concepts>
#include "cgfs/vec2.hpp"

namespace cgfs {

/**
 * @brief A line between two points.
 *
 * @tparam T The type of the coordinates.
 */
template<typename T>
requires std::integral<T> || std::floating_point<T>
struct Line {

    /** @brief The first point. */
    Vec2<T> first;

    /** @brief The last point. */
    Vec2<T> last;

};

}

#endif
