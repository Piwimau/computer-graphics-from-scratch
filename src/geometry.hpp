#ifndef CGFS_GEOMETRY_HPP
#define CGFS_GEOMETRY_HPP

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>
#include <utility>
#include "cgfs/color.hpp"
#include "cgfs/sphere.hpp"
#include "cgfs/types.hpp"
#include "cgfs/util.hpp"
#include "cgfs/vec3.hpp"
#include "prng.hpp"
#include "sampling.hpp"

namespace cgfs {

/** @brief A ray. */
struct Ray {

    /** @brief The origin in world space. */
    Vec3<f32> origin;

    /** @brief The direction in world space. */
    Vec3<f32> direction;

    /** @brief The maximum distance for intersection tests. */
    f32 maxDistance;

};

/** @brief An intersection between a ray and a sphere. */
struct Hit {

    /** @brief The distance along the ray to the hit. */
    f32 distance;

    /** @brief The position of the hit. */
    Vec3<f32> position;

    /** @brief The surface normal at the hit. */
    Vec3<f32> normal;

    /** @brief Whether the ray hit the sphere from outside. */
    bool entering;

};

/** @brief A contribution of a light for direct lighting. */
struct LightSample {

    /** @brief The direction towards the light. */
    Vec3<f32> direction;

    /** @brief The distance up to which the light must be visible. */
    f32 distance;

    /** @brief The incoming radiance. */
    Color radiance;

    /**
     * @brief The solid-angle PDF with which the direction was sampled, or
     * `std::nullopt` for delta bounces (which cannot be MIS-weighted).
     */
    std::optional<f32> pdf;

};

/**
 * @brief Returns an origin for a new ray bouncing off a surface.
 *
 * @param[in] position  The position at which the surface was hit.
 * @param[in] normal    The surface normal at the hit (normalized).
 * @param[in] direction The direction the new ray is traveling towards.
 * @return The origin for the new ray.
 */
constexpr Vec3<f32> offset_origin(
    const Vec3<f32>& position,
    Vec3<f32> normal,
    const Vec3<f32>& direction
) noexcept {
    constexpr f32 ORIGIN = 1.0F / 32.0F;
    constexpr f32 FLOAT_SCALE = 1.0F / 65536.0F;
    constexpr f32 INT_SCALE = 256.0F;
    auto nudge = [](f32 p, f32 n) {
        if (std::abs(p) < ORIGIN) {
            return p + FLOAT_SCALE * n;
        }
        i32 offset = static_cast<i32>(INT_SCALE * n);
        i32 bits = std::bit_cast<i32>(p);
        return std::bit_cast<f32>(bits + ((p < 0.0F) ? -offset : offset));
    };
    if (direction.dot(normal) < 0.0F) {
        normal = -normal;
    }
    return {
        .x = nudge(position.x, normal.x),
        .y = nudge(position.y, normal.y),
        .z = nudge(position.z, normal.z)
    };
}

/**
 * @brief Tries to intersect a sphere with a ray.
 *
 * @param[in] sphere The sphere to test for intersection.
 * @param[in] ray    The ray to test for intersection.
 * @return The intersection between the ray and the sphere, or `std::nullopt`
 * if no intersection exists.
 */
constexpr std::optional<Hit> intersect_sphere(
    const Sphere& sphere,
    const Ray& ray
) noexcept {
    const auto& [center, radius, _] = sphere;
    Vec3<f32> f = ray.origin - center;
    f32 b = -f.dot(ray.direction);
    Vec3<f32> l = f + ray.direction * b;
    f32 d = radius * radius - l.norm_squared();
    if (d < 0.0F) {
        return std::nullopt;
    }
    f32 c = f.norm_squared() - radius * radius;
    f32 q = b + std::copysign(std::sqrt(d), b);
    f32 t0 = (q != 0.0F) ? c / q : 0.0F;
    f32 t1 = q;
    if (t0 > t1) {
        std::swap(t0, t1);
    }
    auto make_hit = [&](f32 distance) {
        Vec3<f32> position = ray.origin + ray.direction * distance;
        Vec3<f32> outwards = (position - center) * (1.0F / radius);
        position = center + outwards * radius;
        bool entering = ray.direction.dot(outwards) < 0.0F;
        return Hit {
            .distance = distance,
            .position = position,
            .normal = entering ? outwards : -outwards,
            .entering = entering
        };
    };
    if ((t0 > 0.0F) && (t0 < ray.maxDistance)) {
        return make_hit(t0);
    }
    if ((t1 > 0.0F) && (t1 < ray.maxDistance)) {
        return make_hit(t1);
    }
    return std::nullopt;
}

/**
 * @brief Returns the versine of the half-angle of a cone subtended by a sphere.
 *
 * @param[in] distanceSquared The squared distance to the center of the sphere.
 * @param[in] radius          The radius of the sphere.
 * @return The versine of the half-angle of the cone subtended by the sphere.
 */
constexpr f32 sphere_versine(f32 distanceSquared, f32 radius) noexcept {
    f32 sinSquared = std::min(radius * radius / distanceSquared, 1.0F);
    return sinSquared / (1.0F + std::sqrt(1.0F - sinSquared));
}

/**
 * @brief Returns the solid-angle PDF of sampling a cone uniformly.
 *
 * @param[in] versine The versine of the half-angle of the cone.
 * @return The solid-angle PDF of sampling the cone uniformly.
 */
constexpr f32 cone_pdf(f32 versine) noexcept {
    return 1.0F / (2.0F * PI<f32> * versine);
}

/**
 * @brief Samples a direction towards a sphere, uniformly by solid angle.
 *
 * @param[in]      center   The center of the sphere.
 * @param[in]      radius   The radius of the sphere.
 * @param[in]      position The position from which to sample.
 * @param[in, out] prng     A pseudorandom number generator.
 * @return A sample on success (with unset radiance), or `std::nullopt` if the
 * position is inside the sphere.
 */
constexpr std::optional<LightSample> sample_sphere(
    const Vec3<f32>& center,
    f32 radius,
    const Vec3<f32>& position,
    Xoshiro128StarStar& prng
) noexcept {
    Vec3<f32> axis = center - position;
    f32 distanceSquared = axis.norm_squared();
    f32 radiusSquared = radius * radius;
    if (distanceSquared <= radiusSquared) {
        return std::nullopt;
    }
    f32 versine = sphere_versine(distanceSquared, radius);
    Vec3<f32> direction = sample_cone(
        axis * (1.0F / std::sqrt(distanceSquared)),
        versine,
        prng
    );
    f32 b = direction.dot(axis);
    f32 d = b * b - (distanceSquared - radiusSquared);
    f32 distance = b - std::sqrt(std::max(d, 0.0F));
    return LightSample {
        .direction = direction,
        .distance = distance,
        .radiance = Color::splat(0.0F),
        .pdf = cone_pdf(versine)
    };
}

/**
 * @brief Returns the PDF for sampling a point on a sphere.
 *
 * @param[in] sphere   The sphere to sample.
 * @param[in] position The reference position for sampling.
 * @return The PDF for sampling a point on the sphere on success, or
 * `std::nullopt` on failure.
 */
constexpr std::optional<f32> sphere_pdf(
    const Sphere& sphere,
    const Vec3<f32>& position
) noexcept {
    f32 distanceSquared = (sphere.center - position).norm_squared();
    if (distanceSquared <= sphere.radius * sphere.radius) {
        return std::nullopt;
    }
    return cone_pdf(sphere_versine(distanceSquared, sphere.radius));
}

}

#endif
