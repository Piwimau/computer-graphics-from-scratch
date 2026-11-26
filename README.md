# Computer Graphics From Scratch

A simple software pathtracer I developed to learn about the fundamentals of
computer graphics.

![Pathtracer](resources/pathtracer.png)

## Motivation

As part of my bachelor's degree, I took an introductory course on computer
graphics that focused heavily on the classic rasterization pipeline and OpenGL
for rendering. Although we implemented a basic raytracer in the final
assignment, I wanted to dive deeper into that topic and learn more about
concepts like materials, indirect lighting, as well as techniques for improving
the quality and performance of renderers. My primary goal was to build a
pathtracer from scratch (i.e., without relying on external libraries) to gain a
deeper understanding of what happens between a scene description and the final
pixels shown on a monitor.

## Features and Limitations

This pathtracer is neither feature-complete nor heavily optimized. That said, it
still features a few common capabilities found in production-grade renderers:

- Somewhat physically-based materials with properties like albedo, roughness,
  metalness, and emission (including a GGX microfacet BSDF with Fresnel
  reflectance)
- Support for basic transparency with refraction, absorption, and nested media
- Global illumination through unidirectional pathtracing with russian roulette
- Direct lighting with next event estimation and multiple importance sampling
- Point, spot, and directional lights, emissive spheres, soft shadows and a
  basic procedural sky with day and sunset presets
- Progressive accumulation of frames with jittered samples (effectively
  supersampling anti-aliasing) and basic tone mapping (Reinhard, ACES, Khronos
  PBR Neutral)
- Multithreaded rendering using a custom thread pool

On the flip side, it has some notable limitations. For instance, spheres are
currently the only supported primitive. The material system is not the most
advanced and could probably use more work (e.g., more complex BSDFs, textures,
etc.). The pathtracer is also not real-time capable, although the performance is
acceptable for some basic interactive demos. Finally, the code turned out to be
somewhat messier than I had hoped when I started the project. Maybe I'll find
the time to clean it up in the future.

## Requirements and Usage

The pathtracer is implemented as a standalone C++ library without any external
dependencies (except for the standard library). To build the project, you need
to have a C++23-compliant compiler and [Meson](https://mesonbuild.com/)
installed on your system. If you meet these requirements, you can go ahead by
following these steps:

1. Clone the repository to a directory of your choice:

   ```shell
   git clone https://github.com/Piwimau/computer-graphics-from-scratch ./computer-graphics-from-scratch
   cd ./computer-graphics-from-scratch
   ```

2. Configure the build process:

   ```shell
   meson setup build
   ```

   By default, this will configure the build process to build an unoptimized
   debug version of the library. If you want to build an optimized release
   version instead, pass the option `--buildtype=release`:

   ```shell
   meson setup build --buildtype=release
   ```

   > [!TIP]
   >
   > Optionally specify the option `-Dnative=true` to enable machine-specific
   > optimizations, which may improve performance.

   The project also comes with a few interactive [demos](demos). These demos
   depend on [SDL3](https://www.libsdl.org/) for window and input handling. If
   you want to try them out, make sure SDL3 is installed on your system and pass
   the option `-Ddemos=true` when configuring the build process.

3. Compile the project:

   ```shell
   meson compile -C build
   ```

4. Optionally, install the library and its headers to your system:

   ```shell
   meson install -C build
   ```

   > [!TIP]
   >
   > Instead of installing the library system-wide, you can also include it as a
   > subproject in your own project. For more information, see the [official
   > documentation](https://mesonbuild.com/Subprojects.html).

5. To run one of the interactive demos (if you have enabled them during the
   configuration step), use the following command:

   ```shell
   ./build/<demo-name> # For example, 'basic-pathtracing' or 'transparency'.
   ```

## Acknowledgements

I was originally inspired to start this project by [Sebastian
Lague's](https://www.youtube.com/@SebastianLague) raytracing series. I can
highly recommend watching it (and other videos on his channel) if you are
interested in computer graphics and related topics. Another good resource is the
book [Computer Graphics From
Scratch](https://gabrielgambetta.com/computer-graphics-from-scratch/) written by
Gabriel Gambetta. I had lots of fun working through it, although I did not
implement everything shown or mentioned in the book, most notably some of the
more advanced extensions. And last but not least, I found the tutorials of
[Learn OpenGL](https://learnopengl.com/) by Joey de Vries helpful.

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file
for more information.
