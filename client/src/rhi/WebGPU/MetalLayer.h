#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// CAMetalLayer: framebufferOnly, triple buffer y vsync del monitor.
void WebGPU_TuneMetalLayer(void* layer, int vsync);
#ifdef __cplusplus
}
#endif
