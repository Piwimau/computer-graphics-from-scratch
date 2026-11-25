#ifndef CGFS_HPP
#define CGFS_HPP

#include "cgfs/aabb.hpp"
#include "cgfs/api.hpp"
#include "cgfs/basis.hpp"
#include "cgfs/camera.hpp"
#include "cgfs/color.hpp"
#include "cgfs/film.hpp"
#include "cgfs/hit.hpp"
#include "cgfs/light.hpp"
#include "cgfs/line.hpp"
#include "cgfs/mat2.hpp"
#include "cgfs/mat3.hpp"
#include "cgfs/material.hpp"
#include "cgfs/object.hpp"
#include "cgfs/pathtracer.hpp"
#include "cgfs/prng.hpp"
#include "cgfs/quat.hpp"
#include "cgfs/rasterizer.hpp"
#include "cgfs/ray.hpp"
#include "cgfs/sampling.hpp"
#include "cgfs/scene.hpp"
#include "cgfs/sky.hpp"
#include "cgfs/sphere.hpp"
#include "cgfs/thread-pool.hpp"
#include "cgfs/types.hpp"
#include "cgfs/util.hpp"
#include "cgfs/vec2.hpp"
#include "cgfs/vec3.hpp"

/** @brief The major version number of CGFS. */
#define CGFS_VERSION_MAJOR 0

/** @brief The minor version number of CGFS. */
#define CGFS_VERSION_MINOR 1

/** @brief The patch version number of CGFS. */
#define CGFS_VERSION_PATCH 0

/** @brief The version string of CGFS. */
#define CGFS_VERSION_STRING "0.1.0"

#endif
