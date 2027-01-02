
/* SPDX-License-Identifier: GPL-3.0-only */
/* Synthetic RGBA8 readback equivalence test. No game data. The compute
 * shader mirrors the upstream Starlet resident-copy implementation. */
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "failed line %d gl=%x egl=%x\n", \
                __LINE__, glGetError(), eglGetError()); \
        return 1; \
    } \
} while (0)

static const char *compute_source =
    "#version 310 es\n"
    "precision highp float;precision highp int;"
    "layout(local_size_x=64)in;"
    "uniform highp sampler2D uImage;"
    "uniform ivec4 uSource;uniform int uOffset;"
    "layout(std430,binding=0)writeonly buffer Pack{highp uint texels[];};"
    "void main(){ivec2 p=ivec2(gl_GlobalInvocationID.xy);"
    "if(p.x>=uSource.z)return;"
    "texels[uOffset+p.y*uSource.w+p.x]="
    "packUnorm4x8(texelFetch(uImage,uSource.xy+p,0));}";

static int compare(GLuint program, int width, int height, unsigned seed)
{
    const size_t bytes = (size_t)width * height * 4;
    uint8_t *original = malloc(bytes), *pixels = malloc(bytes);
    CHECK(original && pixels);
    for (size_t i = 0; i < bytes; ++i)
        original[i] = (uint8_t)((i * 109 + seed * 13 + (i >> 8) * 17) & 255);

    GLuint texture, framebuffer, buffer;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height,
                    GL_RGBA, GL_UNSIGNED_BYTE, original);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, texture, 0);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

    /* The framebuffer path retains the original byte order and rows. */
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    CHECK(!memcmp(original, pixels, bytes));

    /* The Panfrost path packs the same RGBA8 components into an SSBO. */
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_COPY_READ_BUFFER, buffer);
    glBufferData(GL_COPY_READ_BUFFER, bytes, NULL, GL_STREAM_READ);
    glUseProgram(program);
    glUniform4i(glGetUniformLocation(program, "uSource"), 0, 0, width, width);
    glUniform1i(glGetUniformLocation(program, "uOffset"), 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    glDispatchCompute((width + 63) / 64, height, 1);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    GLsync sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    CHECK(sync);
    GLenum status = glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000);
    CHECK(status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED);
    glDeleteSync(sync);
    glBindBuffer(GL_COPY_READ_BUFFER, buffer);
    const void *mapped = glMapBufferRange(GL_COPY_READ_BUFFER, 0, bytes, GL_MAP_READ_BIT);
    CHECK(mapped && !memcmp(mapped, pixels, bytes));
    CHECK(glUnmapBuffer(GL_COPY_READ_BUFFER));
    CHECK(glGetError() == GL_NO_ERROR);

    free(original);
    free(pixels);
    glDeleteBuffers(1, &buffer);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
    return 0;
}

int main(void)
{
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL));
    CHECK(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
    };
    EGLConfig config;
    EGLint count;
    CHECK(eglChooseConfig(display, attributes, &config, 1, &count) && count == 1);
    const EGLint surface_attributes[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, config, surface_attributes);
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    CHECK(surface != EGL_NO_SURFACE && context != EGL_NO_CONTEXT);
    CHECK(eglMakeCurrent(display, surface, surface, context));

    GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 1, &compute_source, NULL);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    CHECK(ok);
    GLuint program = glCreateProgram();
    glAttachShader(program, shader);
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    CHECK(ok);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "uImage"), 0);

    const int widths[] = {1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 65, 127, 128, 129, 256, 640};
    const int heights[] = {1, 2, 3, 7, 16, 33, 64, 128, 480};
    uint64_t total = 0;
    unsigned cases = 0;
    for (unsigned i = 0; i < sizeof(widths) / sizeof(*widths); ++i)
        for (unsigned j = 0; j < sizeof(heights) / sizeof(*heights); ++j) {
            CHECK(compare(program, widths[i], heights[j], cases) == 0);
            total += (uint64_t)widths[i] * heights[j] * 4;
            ++cases;
        }
    printf("PASS %u RGBA8 dimensions, %llu bytes compute vs framebuffer vs original exact; %s\n",
           cases, (unsigned long long)total, glGetString(GL_RENDERER));
    glDeleteProgram(program);
    glDeleteShader(shader);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);
    eglDestroySurface(display, surface);
    eglTerminate(display);
    return 0;
}
