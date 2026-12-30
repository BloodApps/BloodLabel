# The 3D scenes

The package `scene` draws lit 3D into the window of `ui`, next to its text and buttons. `scene/example` shows an invented record with its sleeve. Everything in it is computed by the program; it loads no file and uses no outside picture, font or model.

```sh
./check.sh                               # builds it and checks it
build/bin/scene.example                  # drag to turn, scroll to zoom
```

## The chosen way

`scene` has its own wgpu pipelines and runs them on the graphics device of the window. They draw into a texture, and an image box of `ui` shows that texture. Nothing goes through memory.

For that, `ui-patch/` adds four functions to `ui` (`ui-patch/files/linux/br_scene_host.h`):

| Function | What it gives |
|---|---|
| `br_ui_scene_gpu` | the wgpu device and queue of the window |
| `br_ui_scene_show` | shows a texture view as external image slot 1 to 64 |
| `br_ui_scale_milli` | pixels for each logical point. `ui.Window.pixel_size` answers 0 for a visible window on Linux |
| `br_ui_on_screen` | 0 while the window is hidden, minimized or covered |

The other way is `ui.Window.replace_image`: draw, copy the picture into memory and upload it again. It needs no patch. It was rejected because of what it costs for every picture:

- 3.1 MB copied out and 3.1 MB copied in at 980 × 800 pixels, about 190 MB a second in each direction at 60 pictures per second.
- The processor has to wait until the graphics device has finished, before it can start the next picture.
- Measured here (llvmpipe, two runs each of 200 frames): the copy alone took 2.2 ms in the middle and 2.6 to 2.8 ms for the slowest 1%. The processor time of a frame went from 7.1 ms to 9.3 to 9.6 ms in the middle.

These times are from a computer without a graphics card, where graphics memory is ordinary memory. On a real one they will differ, and we have not measured it.

Blood's own packages were checked first. `gpu` has building blocks and a simulator but no backend. `shader` runs fragment shaders only, without meshes or depth. `materials` is a list of material values. `image` decodes and scales pictures. None of them draws a mesh into a window.

## What is in the picture

- One material shader for every surface: a picture, a colour, roughness and reflectance, lit by two lamps (GGX) and by a studio of four soft lamps that shows in reflections. No environment texture: the studio is a formula.
- Vinyl: grooves stretch the reflections across them, with smooth rings between the songs and a rounded edge.
- Soft shadows: the key light is tested against up to four flat shapes (disk or rectangle) in the shader. There is no shadow map.
- Contact shadows: the floor gets darker along up to four lines where things stand.
- A floor that mirrors: things are drawn a second time below it.
- Glow: very bright places are blurred over four smaller copies and added.
- Highlights are rolled off (Khronos PBR Neutral), and a little noise hides bands in dark areas.
- 4 samples per pixel against jagged edges.

Limits of one renderer: 64 draws (a mirrored thing counts twice), 32 meshes, 16 pictures, 4 renderers.

## When it draws

The scene is drawn only when something changed, and at most 60 times a second.

| Case | What happens |
|---|---|
| Nothing moves | no drawing |
| "Less motion" switched on | nothing moves by itself and a drag does not run on |
| Window unmapped, covered or minimized (X11), or not drawn by the compositor (Wayland) | no drawing |

The switch is in the window. The program does not read a setting of the desktop.

## Without a usable graphics driver

| Case | What you see |
|---|---|
| `ui` cannot open a window (no Vulkan) | a plain X11 window with a still picture, drawn by the processor. Escape closes it |
| the window opens, but the renderer cannot be built (try `--still`) | the normal window with that still picture |
| the driver draws on the processor (llvmpipe) | the normal window, the real scene drawn once. `--force-3d` moves it anyway |

The still picture has simpler light, no glow and no mirroring floor. With no Vulkan and no X11 (a Wayland session without XWayland) the program prints why and ends with 1.

## Measured here

A cloud computer with 4 cores and no graphics card, so every picture was drawn by llvmpipe on the processor. **This says nothing about 60 pictures per second on a real computer**, see the next table for that.

| What | Result |
|---|---|
| Picture in the window compared with the texture | no difference in any pixel (`--check`) |
| Processor time used while nothing moves, over 5 s | 0 |
| The same with less motion on, unmapped or covered, over 3 to 5 s | 0 |
| `--measure` at 1280 × 800, scene 980 × 800 | 60 ms a frame in the middle, 87 ms for the slowest 1%. It fails, as expected |
| Start to one finished picture, live and still | 0.73 s and 0.95 s |
| Size of the program | 8.7 MB |

## Measured on a real computer

Ryzen 9 9950X3D with a Radeon 610M in the processor and an RTX 5080, screen on the RTX 5080 (5120 × 1440, 240 Hz), KDE Wayland. `--measure`, 1,200 pictures. The limit is 17.5 ms for the slowest 1% of the time from picture to picture.

| Window on | Time on the graphics device, middle | Picture to picture, slowest 1% | Result |
|---|---|---|---|
| RTX 5080, picked by the window | 0.2 ms | 16.9 to 17.0 ms (3 runs) | passes |
| RTX 5080, XWayland | 0.15 ms | 19.2 ms (1 run) | fails |
| 610M | 4.6 to 5.3 ms | 18.8 to 19.8 ms (3 runs) | fails |

The window asks for the strong graphics chip (`ui-patch/`), because the 610M missed the target. The 610M is fast enough for the scene: without a pace it drew a picture every 5.8 ms in the middle. Why its pictures are late at a pace of 60 is not proven; the screen hangs on the other card, which may be the reason. A computer that has only a small chip, and the price in battery on a laptop, are not measured.

## What a pixel costs

The shaders were compiled for the chip of an AMD Radeon 610M (`RAPHAEL_MENDOCINO`) with Mesa 25.2.8, without the hardware. These are instructions in the compiled code, counting every branch once, so a single pixel runs fewer:

| Shader | Instructions | Runs per pixel of the scene |
|---|---|---|
| material | 1,301 | 1.05 from the front, up to 1.8 from behind |
| background | 40 | 1 |
| glow, smaller and back | 69 and 57 | about 0.7 together |
| finish | 128 | 1 |

That is about 1,600 instructions per pixel from the front and 2,500 at most. At 1280 × 800 and 60 pictures per second this is 75 to 120 billion a second. A 610M has 2 compute units with 128 lanes at about 2 GHz, so about 250 to 280 billion a second at its peak: **roughly 30% from the front and up to 50% from behind**. This is arithmetic only. It leaves out memory, textures, waiting and everything else the computer draws, so treat it as a reason to measure, not as a result.

Screens with more than one pixel per point need more: the scene is drawn with at most 1.1 million pixels (`BUDGET` in `scene/example/main.blood`) and stretched if the room is larger.

## Measure on your computer

```sh
./check.sh
build/bin/scene.example --measure                # 1,200 frames, fails if the slowest 1% take over 17.5 ms
build/bin/scene.example --frames 600 --unpaced   # as fast as it can
build/bin/scene.example --measure --copy         # the way through memory, to compare
```

Keep the window visible: a hidden one draws nothing and the run does not end. It prints the device, the size of the scene, and `work`, `gpu` and `frame` times in microseconds. `work` is the processor time until the frame is handed over, which can include waiting for the screen. `gpu` is the time until the graphics device has finished.

One thing to watch: [BloodRunner measured](https://github.com/BloodApps/BloodRunner/blob/main/docs/window.md) that a window with only text had late frames on this PC's 610M under KDE Wayland in 2 of 8 runs.

## Not tested

- How it looks on real hardware: nobody has looked yet, only frame times were measured.
- A computer whose only graphics is a small chip with the screen on it.
- Wayland: only on a hidden `weston`. Minimizing, covering, fractional scaling and a 240 Hz screen are untried.
- X11: only on `Xvfb` without a window manager. Minimizing is untried.
- A lost graphics device (driver restart, suspend). The program would end with a message, or worse.
- Touchpads, touch screens and screen readers. The picture has no description for a screen reader.
- Windows and macOS: the C files hold stubs there and were only compiled with `__linux__` undefined.
