#include <cmath>
#include <cstdlib>
#include <format>
#include <generator>
#include <numbers>
#include <print>
#include "cgfs/cgfs.hpp"
#include "sdl-context.hpp"
#include "sdl-delta-timer.hpp"
#include "sdl-fps-counter.hpp"
#include "sdl-window.hpp"

using namespace cgfs;
using namespace cgfs::examples;

/** @brief The width of the window. */
static constexpr isize WIDTH = 1280;

/** @brief The height of the window. */
static constexpr isize HEIGHT = 720;

/** @brief The exposure multiplier for the film. */
static constexpr f32 EXPOSURE = 0.75;

/** @brief The color to draw with. */
static constexpr Color COLOR = { 1.0F, 1.0F, 1.0F };

/**
 * @brief Returns a sequence of lines forming a pentagram.
 *
 * @param[in] width  The width of the canvas.
 * @param[in] height The height of the canvas.
 * @param[in] span   The percentage of the height the pentagram should span.
 * @return A sequence of lines forming the pentagram.
 */
static std::generator<Line<isize>> pentagram(
    f32 width,
    f32 height,
    f32 span = 0.8F
) noexcept {
    f32 pi = std::numbers::pi_v<f32>;
    f32 cos36 = std::cos(pi / 5.0F);
    f32 radius = span * height / (1.0F + cos36);
    f32 cx = width / 2.0F;
    f32 cy = height / 2.0F + radius * (1.0F - cos36) / 2.0F;
    auto vertex = [&](isize k) {
        f32 angle = 2.0F * pi * static_cast<f32>(k) / 5.0F;
        return Vec2<isize> {
            .x = static_cast<isize>(cx + radius * std::sin(angle)),
            .y = static_cast<isize>(cy - radius * std::cos(angle))
        };
    };
    for (isize k = 0; k < 5; k++) {
        co_yield Line<isize> {
            .first = vertex(2 * k % 5),
            .last = vertex(2 * (k + 1) % 5)
        };
    }
}

/**
 * @brief Handles pending SDL events and inputs.
 *
 * @return `true` if the application should continue, `false` otherwise.
 */
static bool handle_events_and_inputs() noexcept {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                return false;
            case SDL_EVENT_KEY_DOWN:
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
                    return false;
                }
                break;
            default:
                break;
        }
    }
    return true;
}

int main() {
    try {
        Film film(WIDTH, HEIGHT, EXPOSURE);
        SdlContext context;
        SdlWindow window("Lines", WIDTH, HEIGHT, 0, true, false);
        SdlDeltaTimer deltaTimer;
        SdlFpsCounter fpsCounter;
        while (handle_events_and_inputs()) {
            film.clear();
            for (const Line<isize>& line : pentagram(WIDTH, HEIGHT)) {
                cgfs::draw_line(line, COLOR, film);
            }
            window.fill(film);
            if (std::optional<f64> fps = fpsCounter.tick()) {
                window.set_title(std::format("Lines | {:.1F} FPS", *fps));
            }
        }
    }
    catch (const std::exception& e) {
        std::println(stderr, "{}", e.what());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
