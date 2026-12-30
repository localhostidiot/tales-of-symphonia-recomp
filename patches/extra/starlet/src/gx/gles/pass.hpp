#pragma once
#include <GLES3/gl32.h>
#include <atomic>
#include <cstdint>
namespace starlet::gx::gl {
class RenderPass {
public:
    void bind(GLenum target, GLuint framebuffer) {
        if (target != GL_FRAMEBUFFER || framebuffer != bound_) open_ = false;
        if (target != GL_READ_FRAMEBUFFER) bound_ = framebuffer;
        glBindFramebuffer(target, framebuffer);
    }
    void draw_full_viewport() { glDrawArrays(GL_TRIANGLES, 0, 3); drawn(); }
    void clear(GLbitfield buffers) { glClear(buffers); drawn(); }
    void drawn() { if (!open_) { open_ = true; count(passes); } }
    void end() { open_ = false; }
    bool open(GLuint framebuffer) const { return open_ && bound_ == framebuffer; }
    static void count(std::atomic<std::uint64_t>& counter) { counter.fetch_add(1, std::memory_order_relaxed); }
    std::atomic<std::uint64_t> passes{0}, switches_avoided{0};
private:
    GLuint bound_ = 0;
    bool open_ = false;
};
}
