#ifndef CGFS_PREPARED_SCENE_HPP
#define CGFS_PREPARED_SCENE_HPP

#include <algorithm>
#include <optional>
#include <ranges>
#include <span>
#include <vector>
#include "cgfs/light.hpp"
#include "cgfs/material.hpp"
#include "cgfs/scene.hpp"
#include "cgfs/sky.hpp"
#include "cgfs/sphere.hpp"
#include "cgfs/types.hpp"
#include "geometry.hpp"

namespace cgfs {

/** @brief An intersection between a ray and a sphere. */
struct SceneHit {

    /** @brief The intersection with the sphere. */
    Hit hit;

    /** @brief The index of the sphere that was hit. */
    isize idx;

};

/** @brief A scene prepared for path tracing. */
struct PreparedScene {

    /** @brief The sky of the scene (if any). */
    const std::optional<Sky>& sky;

    /** @brief The materials of the scene. */
    const std::vector<Material>& materials;

    /**
     * @brief The spheres of the scene.
     *
     * @note The spheres are ordered such that opaque ones come first.
     */
    std::vector<Sphere> spheres;

    /** @brief The number of opaque spheres. */
    isize numOpaqueSpheres = 0;

    /** @brief The lights of the scene, including the sun (if any). */
    std::vector<const Light*> lights;

    /** @brief The indices of the emissive spheres. */
    std::vector<isize> emissiveSphereIndices;

    /** @brief The number of light sources (lights and emissive spheres). */
    isize numLightSources = 0;

    /**
     * @brief The probability of picking a particular light source when
     * choosing one uniformly (or zero if the scene has none).
     */
    f32 lightPickPdf = 0.0F;

    /**
     * @brief Prepares a scene for path tracing.
     *
     * @param[in] scene The scene to prepare.
     */
    explicit PreparedScene(const Scene& scene)
        : sky(scene.sky),
          materials(scene.materials),
          spheres(scene.spheres) {
        auto transparentSpheres = std::ranges::stable_partition(
            spheres,
            [&](const Sphere& sphere) {
                return materials[sphere.materialIdx].is_opaque();
            }
        );
        numOpaqueSpheres = std::ranges::distance(
            spheres.begin(),
            transparentSpheres.begin()
        );
        for (const Light& light : scene.lights) {
            lights.push_back(&light);
        }
        if (sky) {
            lights.push_back(&sky->sunLight);
        }
        for (auto [idx, sphere] : std::views::enumerate(spheres)) {
            if (materials[sphere.materialIdx].is_emissive()) {
                emissiveSphereIndices.push_back(idx);
            }
        }
        numLightSources = std::ssize(lights)
            + std::ssize(emissiveSphereIndices);
        if (numLightSources > 0) {
            lightPickPdf = 1.0F / static_cast<f32>(numLightSources);
        }
    }

    /**
     * @brief Returns the material of a sphere.
     *
     * @param[in] idx The index of the sphere.
     * @return The material of the sphere.
     */
    constexpr const Material& material(isize idx) const noexcept {
        return materials[spheres[idx].materialIdx];
    }

    /**
     * @brief Tries to intersect a ray with the spheres.
     *
     * @param[in] ray   The ray to test for intersection.
     * @param[in] first The index of the first sphere to test.
     * @return The intersection between the ray and the closest sphere, or
     * `std::nullopt` if no intersection exists.
     */
    constexpr std::optional<SceneHit> intersect(
        Ray ray,
        isize first = 0
    ) const noexcept {
        std::optional<SceneHit> closest;
        for (isize idx = first; idx < std::ssize(spheres); idx++) {
            if (std::optional<Hit> hit = intersect_sphere(spheres[idx], ray)) {
                closest = { .hit = *hit, .idx = idx };
                ray.maxDistance = hit->distance;
            }
        }
        return closest;
    }

    /**
     * @brief Determines whether a ray hits any opaque sphere.
     *
     * @param[in] ray The ray to test for intersection.
     * @return `true` if the ray hits an opaque sphere, `false` otherwise.
     */
    constexpr bool occluded(const Ray& ray) const noexcept {
        return std::ranges::any_of(
            std::views::take(spheres, numOpaqueSpheres),
            [&](const Sphere& sphere) {
                return intersect_sphere(sphere, ray).has_value();
            }
        );
    }

};

}

#endif
