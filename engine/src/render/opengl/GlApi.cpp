#include "GlApi.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// WebGL2's getBufferSubData, which reads back the luminance of the automatic exposure: Emscripten gives no address for
// its own glGetBufferSubData, and has it only where WebGL2 is linked in.
using DevexGlEnum = devex::render::opengl::gl::GLenum;
using DevexGlIntptr = devex::render::opengl::gl::GLintptr;
using DevexGlSizeiptr = devex::render::opengl::gl::GLsizeiptr;
EM_JS(void, devexGetBufferSubData, (DevexGlEnum target, DevexGlIntptr offset, DevexGlSizeiptr size, void* data), {
    GLctx.getBufferSubData(target, offset, HEAPU8, data, size);
});
#endif

namespace devex::render::opengl::gl {

const char* loadFunctions(void* (*find)(const char* name))
{
    const char* missing = nullptr;
#define DEVEX_GL_LOAD_REQUIRED(name, result, parameters)                                                                           \
    name = reinterpret_cast<result(DEVEX_GL_CALL*) parameters>(find("gl" #name));                                                  \
    if (name == nullptr && missing == nullptr)                                                                                     \
    {                                                                                                                              \
        missing = "gl" #name;                                                                                                      \
    }
#define DEVEX_GL_LOAD_OPTIONAL(name, result, parameters) name = reinterpret_cast<result(DEVEX_GL_CALL*) parameters>(find("gl" #name));
    DEVEX_GL_FUNCTIONS(DEVEX_GL_LOAD_REQUIRED, DEVEX_GL_LOAD_OPTIONAL)
#undef DEVEX_GL_LOAD_REQUIRED
#undef DEVEX_GL_LOAD_OPTIONAL
#if defined(__EMSCRIPTEN__)
    if (GetBufferSubData == nullptr)
    {
        GetBufferSubData = &devexGetBufferSubData;
    }
#endif
    return missing;
}

} // namespace devex::render::opengl::gl
