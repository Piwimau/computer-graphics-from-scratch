#ifndef CGFS_MEDIUM_STACK_HPP
#define CGFS_MEDIUM_STACK_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <functional>
#include <ranges>
#include <span>
#include "cgfs/color.hpp"
#include "cgfs/material.hpp"
#include "cgfs/sphere.hpp"
#include "cgfs/types.hpp"
#include "cgfs/vec3.hpp"

namespace cgfs {

/** @brief A medium a ray can travel through. */
struct Medium {

    /** @brief The index of the sphere bounding the medium. */
    isize ownerIdx;

    /** @brief The index of refraction. */
    f32 ior;

    /** @brief The absorption. */
    Color absorption;

};

/** @brief A stack for tracking nested media of transparent spheres. */
class MediumStack final {
private:

    /** @brief The maximum nested transparent spheres. */
    static constexpr isize MAX_NESTING = 8;

    /** @brief The medium outside of all spheres. */
    static constexpr Medium VACUUM = {
        .ownerIdx = -1,
        .ior = 1.0F,
        .absorption = Color::splat(0.0F)
    };

    /** @brief The nested media (innermost last). */
    std::array<Medium, MAX_NESTING> _media = { };

    /** @brief The current size of this stack. */
    isize _size = 0;

    /**
     * @brief Returns the medium surrounding a sphere.
     *
     * @param[in] idx The index of the sphere whose surrounding medium to find.
     * @return The medium surrounding the sphere.
     */
    constexpr const Medium& surrounding(isize idx) const noexcept {
        auto end = _media.begin() + _size;
        auto it = std::ranges::find(
            _media.begin(),
            end,
            idx,
            &Medium::ownerIdx
        );
        if (it == end) {
            return current();
        }
        return (it == _media.begin()) ? VACUUM : *(it - 1);
    }

    /**
     * @brief Pushes the medium of a transparent sphere onto this stack.
     *
     * @param[in] idx         The index of the sphere whose medium to push.
     * @param[in] transparent The transparent material of the sphere.
     */
    constexpr void push(isize idx, const Material::Transparent& transparent) {
        assert(_size < MAX_NESTING);
        _media[_size++] = { idx, transparent.ior, transparent.absorption };
    }

public:

    /**
     * @brief Constructs an initial medium stack for a set of spheres.
     *
     * @param[in] spheres   The set of spheres.
     * @param[in] materials The materials of the spheres.
     * @param[in] position  The position of the camera.
     * @return The initial medium stack for the set of spheres.
     */
    static constexpr MediumStack initial(
        std::span<const Sphere> spheres,
        std::span<const Material> materials,
        const Vec3<f32>& position
    ) {
        MediumStack media;
        for (auto [idx, sphere] : std::views::enumerate(spheres)) {
            auto transparent = materials[sphere.materialIdx].as_transparent();
            if (
                transparent
                    && ((sphere.center - position).norm_squared()
                        <= sphere.radius * sphere.radius)
            ) {
                media.push(idx, *transparent);
            }
        }
        std::ranges::sort(
            media._media.begin(),
            media._media.begin() + media._size,
            std::greater<f32>(),
            [&](const Medium& medium) {
                return spheres[medium.ownerIdx].radius;
            }
        );
        return media;
    }

    /**
     * @brief Returns the medium the ray is currently traveling through.
     *
     * @return The medium the ray is currently traveling through.
     */
    constexpr const Medium& current() const noexcept {
        return (_size == 0) ? VACUUM : _media[_size - 1];
    }

    /**
     * @brief Returns the ratio of the indices of refraction at an interface.
     *
     * @param[in] idx         The index of the transparent sphere that was hit.
     * @param[in] transparent The transparent material of the sphere.
     * @param[in] entering    Whether the sphere is entered or left.
     * @return The ratio of the indices of refraction at the interface.
     */
    constexpr f32 eta(
        isize idx,
        const Material::Transparent& transparent,
        bool entering
    ) const noexcept {
        return entering
            ? current().ior / transparent.ior
            : transparent.ior / surrounding(idx).ior;
    }

    /**
     * @brief Returns the fraction of light that survives traveling through the
     * current medium.
     *
     * @param[in] distance The distance traveled.
     * @return The fraction of light that survives traveling through the current
     * medium.
     */
    constexpr Color transmittance(f32 distance) const noexcept {
        if (_size == 0) {
            return Color::splat(1.0F);
        }
        distance = std::max(distance, 0.0F);
        Color absorption = current().absorption;
        auto f = [distance](f32 a) {
            return (a > 0.0F) ? std::exp(-a * distance) : 1.0F;
        };
        return {
            .r = f(absorption.r),
            .g = f(absorption.g),
            .b = f(absorption.b)
        };
    }

    /**
     * @brief Enters or leaves a transparent sphere.
     *
     * @param[in] idx         The index of the sphere that was hit.
     * @param[in] transparent The transparent material of the sphere.
     * @param[in] entering    Whether the sphere is entered or left.
     */
    constexpr void transition(
        isize idx,
        const Material::Transparent& transparent,
        bool entering
    ) {
        if (entering) {
            push(idx, transparent);
        }
        else {
            auto end = std::remove_if(
                _media.begin(),
                _media.begin() + _size,
                [&](const Medium& medium) { return medium.ownerIdx == idx; }
            );
            _size = end - _media.begin();
        }
    }

};

}

#endif
