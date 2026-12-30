// What `ui` gives the package `scene`, so that its own pipelines can draw into a texture that an
// image box shows without any copy through memory. All four functions are for the UI thread.
#pragma once
#include <stdint.h>

typedef struct {
    void    *instance, *adapter, *device, *queue; // WGPU handles, borrowed from the window
    uint32_t max_dim;                             // widest and tallest texture
} BrSceneGpu;

// 1 and fills `out` when the window at `host` has a graphics device.
uint32_t br_ui_scene_gpu(uint64_t host, BrSceneGpu *out);
// Shows the WGPUTextureView `view` as external image `slot` (1..64), and keeps its own reference.
// NULL takes the image away. 1 on success.
uint32_t br_ui_scene_show(uint64_t host, uint32_t slot, void *view);
// Pixels of the window for one logical point, times 1000; 0 without a window. `ui.Window.pixel_size`
// only answers for a window without a screen.
uint32_t br_ui_scale_milli(uint64_t host);
// 0 while nothing of the window can be seen: hidden, minimized, not drawn by the compositor.
uint32_t br_ui_on_screen(uint64_t host);
