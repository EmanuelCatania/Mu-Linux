#pragma once
// Navegador: el backend OpenGL corre sobre WebGL 2 (OpenGL ES 3.0).  Acá está lo
// que el código común usa y WebGL 2 no tiene; en escritorio no cambia nada.
// Se incluye después de glad.h.
#ifdef __EMSCRIPTEN__
#include <cstring>
namespace WebGL2 {
// El juego dibuja en un framebuffer propio y Present lo copia al canvas.  La
// página muestra el canvas cada vez que el cliente le cede el control, también a
// mitad de un cuadro que espera una descarga, y WebGL no garantiza el formato de
// su profundidad, que las sombras copian.
constexpr GLenum DepthFormat = GL_DEPTH24_STENCIL8;
bool Initialize();
GLuint Framebuffer();
void Present();

// Los shaders son de GLSL 3.30: cambia la línea de #version y ES pide precisión.
inline void ShaderSource(GLuint shader, const char* source) {
    const char* body = std::strchr(source, '\n');
    const char* parts[] = { "#version 300 es\nprecision highp float; precision highp int;"
                            "precision highp sampler2D; precision highp sampler2DShadow;", body ? body : source };
    glad_glShaderSource(shader, 2, parts, nullptr);
}
inline void MultiDrawElements(GLenum mode, const GLsizei* counts, GLenum type, const void* const* offsets, GLsizei draws) {
    for (GLsizei i = 0; i < draws; ++i) glad_glDrawElements(mode, counts[i], type, offsets[i]);
}
inline void DrawBuffer(GLenum buffer) { glad_glDrawBuffers(1, &buffer); }
}
#undef glShaderSource
#define glShaderSource(shader, count, source, length) ::WebGL2::ShaderSource(shader, *(source))
#undef glMultiDrawElements
#define glMultiDrawElements(...) ::WebGL2::MultiDrawElements(__VA_ARGS__)
#undef glDrawBuffer
#define glDrawBuffer(buffer) ::WebGL2::DrawBuffer(buffer)
// Preguntar por errores frena el cuadro hasta que contesta el proceso de la
// placa; el navegador ya los escribe en su consola.
#undef glGetError
#define glGetError() GL_NO_ERROR
#endif
