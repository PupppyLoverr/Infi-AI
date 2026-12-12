# Cutefish Toolkit

The UI toolkit of the Cutefish desktop: a Wayland client for
cutefish-compositor, drawing with Skia on GLES, with retained views, text
layout, controls and frame-paced animation.

## Dependencies

### Debian/Ubuntu

```shell
sudo apt install cmake ninja-build clang pkg-config python3 git \
    libwayland-dev wayland-protocols libegl-dev libgles-dev libxkbcommon-dev libsystemd-dev \
    libfontconfig-dev libfreetype-dev libharfbuzz-dev libicu-dev \
    libpng-dev libjpeg-dev zlib1g-dev libexpat1-dev \
    libwebp-dev libtiff-dev libheif-dev libjxl-dev
```

### Arch Linux

```shell
sudo pacman -S --needed base-devel cmake ninja clang pkgconf python git \
    wayland wayland-protocols libglvnd libxkbcommon systemd-libs fontconfig freetype2 harfbuzz icu \
    libpng libjpeg-turbo zlib expat libwebp libtiff libheif libjxl
```

## Build

Skia is fetched at a pinned revision and built as part of the project:

```shell
scripts/fetch-skia.sh
mkdir build
cd build
cmake ..
make
```

`examples/` has a demo window, `cutefish-toolkit-demo`, and
`cutefish-toolkit-gallery` with every control.

## Drawing without a GPU

Windows draw with OpenGL ES through Skia. On a machine whose GPU does not draw in hardware (no DRM
render node, or a virtual display without 3D such as virtio-gpu without virgl, bochs, cirrus, qxl or
simpledrm) GL would run in software on llvmpipe, which costs tens of megabytes in every process that
loads it. There the toolkit draws with the CPU into shared-memory (`wl_shm`) buffers instead and loads
no GL driver at all. `CUTEFISH_SOFTWARE_RENDERING=1` asks for CPU drawing anywhere, and `=0` for GL
anywhere. Subsurfaces, which other threads draw with GL, are not made then: their users draw in
software, as they do headless.

## License

BSD-3-Clause; see [LICENSE](LICENSE).
