#include "platform/GL/glad.h"
#include "rhi/GL/WebGL2.h"
#include <emscripten/html5.h>

namespace WebGL2 {
namespace {
GLuint framebuffer = 0, color = 0, depth = 0;
int width = 0, height = 0;

// El canvas cambia de tamaño con la página.
bool Resize() {
    int w = 0, h = 0;
    emscripten_webgl_get_drawing_buffer_size(emscripten_webgl_get_current_context(), &w, &h);
    if (framebuffer && w == width && h == height) return true;
    if (!framebuffer) { glGenFramebuffers(1, &framebuffer); glGenRenderbuffers(1, &color); glGenRenderbuffers(1, &depth); }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, color); glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, DepthFormat, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
    width = w; height = h;
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}
}

bool Initialize() { return Resize(); }
GLuint Framebuffer() { return framebuffer; }

void Present() {
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    if (scissor) glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    if (scissor) glEnable(GL_SCISSOR_TEST);
    Resize();
}
}
