#include <algorithm>
#include <cmath>
#include <optional>
#include <random>
#include "bsdf.hpp"
#include "cgfs/color.hpp"
#include "cgfs/pathtracer.hpp"
#include "cgfs/types.hpp"
#include "cgfs/util.hpp"
#include "cgfs/vec3.hpp"
#include "geometry.hpp"
#include "lighting.hpp"
#include "medium-stack.hpp"
#include "prepared-scene.hpp"
#include "prng.hpp"

namespace cgfs {

/** @brief The maximum number of bounces per path. */
static constexpr isize MAX_DEPTH = 16;

/** @brief The bounce after which russian roulette starts. */
static constexpr isize RUSSIAN_ROULETTE_DEPTH = 2;

/** @brief The minimum survival probability of russian roulette. */
static constexpr f32 MIN_SURVIVAL = 0.05F;

/** @brief The maximum indirect radiance contribution. */
static constexpr f32 MAX_INDIRECT_RADIANCE = 10.0F;

/**
 * @brief Restricts the radiance based on the maximum indirect contribution and
 * depth.
 *
 * @param[in] radiance The radiance that may need to be restricted.
 * @param[in] depth    The trace depth.
 * @return The restricted radiance.
 *
 * @note This is biased, but a reliable method for reducing bright pixel
 * ("fireflies") caused by high indirect radiance contributions. For direct
 * contributions (i.e., `depth == 0`), this restriction is not applied.
 */
static constexpr Color restrict_radiance(
    const Color& radiance,
    isize depth
) noexcept {
    if (depth == 0) {
        return radiance;
    }
    f32 max = radiance.max();
    return (max > MAX_INDIRECT_RADIANCE)
        ? radiance * (MAX_INDIRECT_RADIANCE / max)
        : radiance;
}

/**
 * @brief Traces a ray through a scene, accumulating radiance along the way.
 *
 * @param[in]      scene The prepared scene to trace the ray through.
 * @param[in]      media The media at the ray origin.
 * @param[in]      ray   The ray to trace.
 * @param[in, out] prng  A pseudorandom number generator.
 * @return The accumulated radiance along the ray.
 */
static constexpr Color trace(
    const PreparedScene& scene,
    MediumStack media,
    Ray ray,
    Xoshiro128StarStar& prng
) noexcept {
    Color radiance = Color::splat(0.0F);
    Color throughput = Color::splat(1.0F);
    std::optional<f32> previousPdf;
    for (isize depth = 0; depth < MAX_DEPTH; depth++) {
        std::optional<SceneHit> sceneHit = scene.intersect(ray);
        if (!sceneHit) {
            if (scene.sky) {
                radiance += restrict_radiance(
                    throughput
                        * sky_radiance(*scene.sky, ray.direction, !previousPdf),
                    depth
                );
            }
            break;
        }
        const auto& [hit, idx] = *sceneHit;
        const auto& [distance, position, normal, entering] = hit;
        const Material& material = scene.material(idx);
        throughput *= media.transmittance(distance);
        if (entering && material.is_emissive()) {
            f32 weight = 1.0F;
            if (previousPdf) {
                const Sphere& sphere = scene.spheres[idx];
                if (auto spherePdf = sphere_pdf(sphere, ray.origin)) {
                    weight = power_heuristic(
                        *previousPdf,
                        *spherePdf * scene.lightPickPdf
                    );
                }
            }
            radiance += restrict_radiance(
                throughput * material.emission() * weight,
                depth
            );
        }
        Bounce bounce;
        Vec3<f32> view = -ray.direction;
        auto transparent = material.as_transparent();
        if (transparent && (prng.next_f32() < transparent->transparency)) {
            bounce = sample_dielectric(
                normal,
                view,
                media.eta(idx, *transparent, entering),
                prng
            );
        }
        else {
            MicrofacetBsdf bsdf(
                material.f0(),
                material.diffuse(),
                material.roughness(),
                normal,
                view
            );
            radiance += restrict_radiance(
                throughput
                    * direct_lighting(scene, *sceneHit, media, bsdf, prng),
                depth
            );
            std::optional<Bounce> temp = bsdf.sample(prng);
            if (!temp) {
                break;
            }
            bounce = *temp;
        }
        throughput *= bounce.weight;
        f32 throughputMax = throughput.max();
        if (throughputMax <= 0.0F) {
            break;
        }
        if (depth >= RUSSIAN_ROULETTE_DEPTH) {
            f32 survival = std::clamp(throughputMax, MIN_SURVIVAL, 1.0F);
            if (prng.next_f32() >= survival) {
                break;
            }
            throughput *= 1.0F / survival;
        }
        if (bounce.transmitted) {
            media.transition(idx, *transparent, entering);
        }
        previousPdf = bounce.pdf;
        ray.origin = offset_origin(position, normal, bounce.direction);
        ray.direction = bounce.direction;
    }
    return radiance;
}

CGFS_API void pathtrace(
    const Scene& scene,
    ThreadPool& threadPool,
    Film& film
) {
    PreparedScene preparedScene(scene);
    f32 width = static_cast<f32>(film.width());
    f32 height = static_cast<f32>(film.height());
    f32 minX = -width / 2.0F;
    f32 maxY = height / 2.0F;
    f32 scale = 2.0F * std::tan(scene.camera.fov() / 2.0F) / height;
    Mat3<f32> viewToWorld = scene.camera.orientation().to_mat3();
    Vec3<f32> position = scene.camera.position();
    MediumStack media = MediumStack::initial(
        preparedScene.spheres,
        preparedScene.materials,
        position
    );
    std::random_device device;
    u64 baseSeed = (static_cast<u64>(device()) << 32) | device();
    for (isize y = 0; y < film.height(); y++) {
        SplitMix64 splitMix64(baseSeed + y);
        u64 seed = splitMix64.next();
        threadPool.post(
            [&, y, seed]() {
                Xoshiro128StarStar prng(seed);
                for (isize x = 0; x < film.width(); x++) {
                    Vec3<f32> direction = {
                        .x = (minX + static_cast<f32>(x) + prng.next_f32())
                            * scale,
                        .y = (maxY - static_cast<f32>(y + 1) + prng.next_f32())
                            * scale,
                        .z = -1.0F
                    };
                    Ray ray = {
                        .origin = position,
                        .direction = (viewToWorld * direction).normalize(),
                        .maxDistance = INF<f32>
                    };
                    film.add_sample(
                        { .x = x, .y = y },
                        trace(preparedScene, media, ray, prng)
                    );
                }
            }
        );
    }
    threadPool.wait_idle();
    film.end_frame();
}

}
