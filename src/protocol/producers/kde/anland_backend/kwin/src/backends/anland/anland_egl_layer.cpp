/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later

    The only place where KWin meets the HuskWD presentation chain. KWin still
    renders the complete desktop; this layer just renders it into the buffer
    the Android consumer published.
*/
#include "anland_egl_layer.h"
#include "anland_backend.h"
#include "anland_egl_backend.h"
#include "anland_output.h"

#include "core/graphicsbuffer.h"
#include "opengl/eglbackend.h"
#include "opengl/eglnativefence.h"
#include "opengl/glframebuffer.h"
#include "opengl/gltexture.h"
#include "opengl/glutils.h"

#include <epoxy/gl.h>
#include <unistd.h>

extern "C" {
#include <anland_de_backend.h>
#include <anland_device.h>
}

namespace KWin
{

AnlandEglLayer::AnlandEglLayer(BackendOutput *output, AnlandEglBackend *backend)
    : OutputLayer(output, OutputLayerType::Primary)
    , m_backend(backend)
{
}

AnlandEglLayer::~AnlandEglLayer()
{
    m_backend->openglContext()->makeCurrent();
}

bool AnlandEglLayer::importTargetSlot(uint32_t index)
{
    if (index >= m_targets.size()) {
        return false;
    }

    Target &slot = m_targets[index];
    if (slot.framebuffer) {
        return true;
    }

    anland_de_backend *present = m_backend->backend()->present();
    anland_device *device = anland_de_backend_device(present);
    if (!device) {
        return false;
    }

    anland_device_fb_t fb = {};
    fb.fd = -1;
    if (anland_device_get_drm_fb(device, static_cast<int>(index), &fb) < 0) {
        return false;
    }

    if (fb.format == 0 || fb.width == 0 || fb.height == 0) {
        if (fb.fd >= 0) {
            ::close(fb.fd);
        }
        return false;
    }

    DmaBufAttributes attributes;
    attributes.planeCount = 1;
    attributes.width = static_cast<int>(fb.width);
    attributes.height = static_cast<int>(fb.height);
    attributes.format = fb.format;
    attributes.modifier = fb.modifier;
    attributes.fd[0] = FileDescriptor(fb.fd);
    attributes.pitch[0] = fb.stride;
    attributes.offset[0] = fb.offset;

    slot.texture = m_backend->importDmaBufAsTexture(attributes);
    if (!slot.texture) {
        return false;
    }
    slot.framebuffer = std::make_unique<GLFramebuffer>(slot.texture.get());
    slot.width = fb.width;
    slot.height = fb.height;
    return true;
}

bool AnlandEglLayer::importTargets(uint64_t generation, uint32_t count)
{
    if (count == 0 || count > m_targets.size()) {
        return false;
    }

    if (generation != m_generation || count != m_count) {
        releaseBuffers();
        m_generation = generation;
        m_count = count;
    }

    for (uint32_t i = 0; i < count; ++i) {
        if (!importTargetSlot(i)) {
            releaseBuffers();
            return false;
        }
    }

    m_backend->backend()->setOutputGeometry(QSize(static_cast<int>(m_targets[0].width),
                                                  static_cast<int>(m_targets[0].height)));
    m_haveTarget = true;
    return true;
}

std::optional<OutputLayerBeginFrameInfo> AnlandEglLayer::doBeginFrame()
{
    if (m_backend->backend()->output()->hasPendingFrame()) {
        return std::nullopt;
    }

    m_backend->openglContext()->makeCurrent();

    anland_de_backend *present = m_backend->backend()->present();
    anland_de_target_t target = {};
    /* Follow the proven Mutter path: buffer-ready publishes a target, and the
     * compositor renders that target immediately. get_writable_target() adds a
     * second ownership check that races the consumer's slot rotation. */
    if (anland_de_backend_get_target(present, &target) != 0) {
        return std::nullopt;
    }

    if (!m_haveTarget || target.generation != m_generation || target.count != m_count) {
        if (!importTargets(target.generation, target.count)) {
            return std::nullopt;
        }
    }

    if (target.index >= m_count || !m_targets[target.index].framebuffer) {
        return std::nullopt;
    }

    m_index = target.index;
    m_width = m_targets[target.index].width;
    m_height = m_targets[target.index].height;
    m_backend->backend()->setOutputGeometry(QSize(static_cast<int>(m_width), static_cast<int>(m_height)));

    /* A consumer buffer rotates through a small slot set. Clear the whole slot
     * before KWin paints so stale RGB from a previous cursor position can never
     * survive in a transparent area. The alpha-only clear after painting keeps
     * the Android surface opaque even when KWin clears its scene with alpha 0. */
    GLFramebuffer::pushFramebuffer(m_targets[target.index].framebuffer.get());
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    GLFramebuffer::popFramebuffer();

    return OutputLayerBeginFrameInfo{
        .renderTarget = RenderTarget(m_targets[target.index].framebuffer.get()),
        .repaint = Region::infinite(),
    };
}

bool AnlandEglLayer::doEndFrame(const Region &renderedDeviceRegion, const Region &damagedDeviceRegion, OutputFrame *frame)
{
    Q_UNUSED(renderedDeviceRegion);
    Q_UNUSED(damagedDeviceRegion);
    Q_UNUSED(frame);

    // The Anland transport is an opaque desktop surface. KWin clears the
    // scene background with alpha 0, which makes SurfaceFlinger retain old
    // cursor pixels from previous buffers. Preserve rendered RGB, but make
    // every committed pixel opaque so a rotated target fully replaces the
    // previous frame.
    GLFramebuffer::pushFramebuffer(m_targets[m_index].framebuffer.get());
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    GLFramebuffer::popFramebuffer();

    glFlush();
    EGLNativeFence acquireFence(m_backend->eglDisplayObject());
    if (!acquireFence.isValid()) {
        /* The Android consumer must not sample the dmabuf while Mesa is still
         * writing it. Keep the proven synchronous fallback until an exported
         * native fence is available for this GPU stack. */
        glFinish();
    }

    anland_de_backend *present = m_backend->backend()->present();
    anland_layer_state_t state = {};
    state.layer_id = m_backend->backend()->layerId();
    state.buffer_id = static_cast<uint64_t>(m_index) + 1;
    state.destination = anland_rect_t{0, 0, m_width, m_height};
    state.z_order = 0;
    state.opacity = 1.0f;
    state.visible = true;
    state.acquire_fence_fd = acquireFence.fileDescriptor().get();

    uint64_t commitId = 0;
    if (anland_de_backend_commit(present, &state, 1, &commitId) != 0) {
        return false;
    }
    if (anland_de_backend_present(present) != 0) {
        return false;
    }
    m_backend->backend()->output()->frameSubmitted(commitId);
    return true;
}

DrmDevice *AnlandEglLayer::scanoutDevice() const
{
    return m_backend->backend()->drmDevice();
}

QHash<uint32_t, QList<uint64_t>> AnlandEglLayer::supportedDrmFormats() const
{
    const auto display = m_backend->eglDisplayObject();
    if (!display) {
        return {};
    }
    return display->nonExternalOnlySupportedDrmFormats();
}

void AnlandEglLayer::releaseBuffers()
{
    m_backend->openglContext()->makeCurrent();
    for (Target &target : m_targets) {
        target.framebuffer.reset();
        target.texture.reset();
        target.width = 0;
        target.height = 0;
    }
    m_generation = 0;
    m_index = 0;
    m_count = 0;
    m_width = 0;
    m_height = 0;
    m_haveTarget = false;
}

} // namespace KWin
