#import "rhi/WebGPU/MetalLayer.h"
#import <QuartzCore/CAMetalLayer.h>

void WebGPU_TuneMetalLayer(void* layer, int vsync)
{
    if (!layer) return;
    @autoreleasepool {
        CAMetalLayer* metal = (__bridge CAMetalLayer*)layer;
        // CopySrc en el swapchain (posproceso, agua, Print Screen / ReadPixels):
        // framebufferOnly=YES vuelve ilegal el blit y Dawn puede perder el dispositivo.
        metal.framebufferOnly = NO;
        metal.presentsWithTransaction = NO;
        metal.maximumDrawableCount = 3;
        // 97k: 1 texel por punto lógico. Retina 2x cuadruplica el ancho de banda sin ganancia.
        metal.contentsScale = 1.0;
        if (@available(macOS 10.13, *)) {
            metal.displaySyncEnabled = vsync ? YES : NO;
        }
    }
}
