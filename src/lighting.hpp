#ifndef CGFS_LIGHTING_HPP
#define CGFS_LIGHTING_HPP

#include <algorithm>
#include <cmath>
#include <optional>
#include <type_traits>
#include <variant>
#include "bsdf.hpp"
#include "cgfs/color.hpp"
#include "cgfs/light.hpp"
#include "cgfs/sky.hpp"
#include "cgfs/types.hpp"
#include "cgfs/util.hpp"
#include "cgfs/vec3.hpp"
#include "geometry.hpp"
#include "medium-stack.hpp"
#include "prepared-scene.hpp"
#include "prng.hpp"
#include "sampling.hpp"

namespace cgfs {

/** @brief The maximum number of surfaces a shadow ray may cross. */
constexpr isize MAX_SHADOW_CROSSINGS = 16;

/**
 * @brief Returns the MIS weight for the first of two strategies using the power
 * heuristic.
 *
 * @param[in] lhs The PDF of the first strategy.
 * @param[in] rhs The PDF of the second strategy.
 * @return The MIS weight for the first strategy.
 */
constexpr f32 power_heuristic(f32 lhs, f32 rhs) noexcept {
    return lhs * lhs / (lhs * lhs + rhs * rhs);
}

/**
 * @brief Returns the radiance of a sky in a direction.
 *
 * @param[in] sky        The sky to sample.
 * @param[in] direction  The direction in which to sample.
 * @param[in] includeSun Whether to include the sun light's contribution.
 * @return The radiance of the sky in the direction.
 */
constexpr Color sky_radiance(
    const Sky& sky,
    const Vec3<f32>& direction,
    bool includeSun
) noexcept {
    const Light::Directional& sun = *sky.sunLight.as_directional();
    f32 glow = std::max(direction.dot(-sun.direction), 0.0F);
    glow *= glow;
    glow *= glow;
    Color horizon = Color::lerp(sky.horizon, sky.sunLight.color(), glow);
    f32 t = std::clamp(direction.y, 0.0F, 1.0F);
    f32 inv = 1.0F - t;
    t = 1.0F - inv * inv * inv;
    Color radiance = Color::lerp(horizon, sky.zenith, t);
    if (
        includeSun
            && (sun.cosAngularRadius < 1.0F)
            && (direction.dot(-sun.direction) >= sun.cosAngularRadius)
    ) {
        f32 solidAngle = 2.0F * PI<f32> * (1.0F - sun.cosAngularRadius);
        radiance += sky.sunLight.color()
            * (sky.sunLight.intensity() / solidAngle);
    }
    return radiance;
}

/**
 * @brief Returns the fraction of light that survives a shadow ray.
 *
 * @param[in] scene The prepared scene.
 * @param[in] media The media through which the shadow ray travels.
 * @param[in] ray   The shadow ray.
 * @return The fraction of light that survives the shadow ray.
 */
constexpr Color shadow_transmittance(
    const PreparedScene& scene,
    MediumStack media,
    Ray ray
) noexcept {
    // Quickly test for intersections with opaque spheres, which fully block
    // the shadow ray, allowing us to skip more expensive calculations.
    if (scene.occluded(ray)) {
        return Color::splat(0.0F);
    }
    Color transmittance = Color::splat(1.0F);
    for (isize i = 0; i < MAX_SHADOW_CROSSINGS; i++) {
        std::optional<SceneHit> sceneHit = scene.intersect(
            ray,
            scene.numOpaqueSpheres
        );
        if (!sceneHit) {
            return transmittance * media.transmittance(ray.maxDistance);
        }
        const auto& [hit, idx] = *sceneHit;
        const auto& [distance, position, normal, entering] = hit;
        transmittance *= media.transmittance(distance);
        auto transparent = scene.material(idx).as_transparent();
        f32 eta = media.eta(idx, *transparent, entering);
        transmittance *= transparent->transparency
            * dielectric_straight_transmittance(normal, -ray.direction, eta);
        media.transition(idx, *transparent, entering);
        ray.origin = offset_origin(position, normal, ray.direction);
        ray.maxDistance -= distance;
    }
    return Color::splat(0.0F);
}

/**
 * @brief Samples a point or spot light.
 *
 * @tparam T The type of the light.
 * @param[in]      light    The properties of the light.
 * @param[in]      position The position at which to sample.
 * @param[in, out] prng     A pseudorandom number generator.
 * @return The sample of the light.
 */
template<typename T>
constexpr LightSample sample_light(
    const T& light,
    const Vec3<f32>& position,
    Xoshiro128StarStar& prng
) noexcept {
    Vec3<f32> axis = light.position - position;
    f32 distance = axis.norm();
    const auto& [c, l, q] = light.attenuation;
    LightSample result = {
        .direction = axis * (1.0F / distance),
        .distance = distance,
        .radiance = Color::splat(
            1.0F / (c + l * distance + q * distance * distance)
        ),
        .pdf = std::nullopt
    };
    if (light.radius > 0.0F) {
        auto sample = sample_sphere(
            light.position,
            light.radius,
            position,
            prng
        );
        if (sample) {
            result.direction = sample->direction;
            result.distance = sample->distance;
        }
    }
    if constexpr (std::is_same_v<T, Light::Spot>) {
        f32 cosAngle = (-axis).normalize().dot(light.direction);
        f32 t = std::clamp(
            (cosAngle - light.cosOuterCutoff)
                / std::max(
                    light.cosInnerCutoff - light.cosOuterCutoff,
                    1.0E-6F
                ),
            0.0F,
            1.0F
        );
        result.radiance *= t * t * (3.0F - 2.0F * t);
    }
    return result;
}

/**
 * @brief Samples a directional light.
 *
 * @param[in]      directional The properties of the directional light.
 * @param[in]      position    The position at which to sample (unused).
 * @param[in, out] prng        A pseudorandom number generator.
 * @return The sample of the directional light.
 */
constexpr LightSample sample_light(
    const Light::Directional& directional,
    [[maybe_unused]] const Vec3<f32>& position,
    Xoshiro128StarStar& prng
) noexcept {
    Vec3<f32> direction = -directional.direction;
    if (directional.cosAngularRadius < 1.0F) {
        direction = sample_cone(
            direction,
            1.0F - directional.cosAngularRadius,
            prng
        );
    }
    return {
        .direction = direction,
        .distance = INF<f32>,
        .radiance = Color::splat(1.0F),
        .pdf = std::nullopt
    };
}

/**
 * @brief Returns the contribution of a light sample.
 *
 * @param[in] scene  The prepared scene.
 * @param[in] hit    The hit information.
 * @param[in] media  The media at the hit.
 * @param[in] bsdf   The BSDF at the hit.
 * @param[in] sample The light sample.
 * @return The contribution of the light sample.
 */
constexpr Color shade(
    const PreparedScene& scene,
    const Hit& hit,
    const MediumStack& media,
    const MicrofacetBsdf& bsdf,
    const LightSample& sample
) noexcept {
    f32 cosTheta = hit.normal.dot(sample.direction);
    if ((cosTheta <= 0.0F) || (sample.radiance.max() <= 0.0F)) {
        return Color::splat(0.0F);
    }
    f32 scale = cosTheta;
    if (sample.pdf) {
        scale *= power_heuristic(*sample.pdf, bsdf.pdf(sample.direction))
            / *sample.pdf;
    }
    Color contribution = sample.radiance * bsdf.eval(sample.direction) * scale;
    if (contribution.max() <= 0.0F) {
        return Color::splat(0.0F);
    }
    Ray shadowRay = {
        .origin = offset_origin(hit.position, hit.normal, sample.direction),
        .direction = sample.direction,
        .maxDistance = sample.distance
    };
    return contribution * shadow_transmittance(scene, media, shadowRay);
}

/**
 * @brief Returns the direct lighting at a position.
 *
 * @param[in]      scene    The prepared scene.
 * @param[in]      sceneHit The hit information.
 * @param[in]      media    The media at the hit.
 * @param[in]      bsdf     The BSDF at the hit.
 * @param[in, out] prng     A pseudorandom number generator.
 * @return The direct lighting at the position.
 */
constexpr Color direct_lighting(
    const PreparedScene& scene,
    const SceneHit& sceneHit,
    const MediumStack& media,
    const MicrofacetBsdf& bsdf,
    Xoshiro128StarStar& prng
) noexcept {
    if (scene.numLightSources == 0) {
        return Color::splat(0.0F);
    }
    const auto& [hit, idx] = sceneHit;
    isize pick = std::min(
        static_cast<isize>(
            prng.next_f32() * static_cast<f32>(scene.numLightSources)
        ),
        scene.numLightSources - 1
    );
    isize numLights = std::ssize(scene.lights);
    if (pick < numLights) {
        const Light& light = *scene.lights[pick];
        LightSample sample = std::visit(
            [&](const auto& kind) {
                return sample_light(kind, hit.position, prng);
            },
            light.kind()
        );
        sample.radiance *= light.color() * light.intensity();
        return shade(scene, hit, media, bsdf, sample)
            * (1.0F / scene.lightPickPdf);
    }
    isize emissiveIdx = scene.emissiveSphereIndices[pick - numLights];
    if (emissiveIdx == idx) {
        return Color::splat(0.0F);
    }
    const Sphere& sphere = scene.spheres[emissiveIdx];
    if (
        auto sample = sample_sphere(
            sphere.center,
            sphere.radius,
            hit.position,
            prng
        )
    ) {
        sample->radiance = scene.material(emissiveIdx).emission();
        sample->distance *= 0.999F;
        *sample->pdf *= scene.lightPickPdf;
        return shade(scene, hit, media, bsdf, *sample);
    }
    return Color::splat(0.0F);
}

}

#endif
