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

bool AnlandEglLayer::importTarget(uint32_t index)
{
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

    m_texture = m_backend->importDmaBufAsTexture(attributes);
    if (!m_texture) {
        return false;
    }
    m_framebuffer = std::make_unique<GLFramebuffer>(m_texture.get());
    m_width = fb.width;
    m_height = fb.height;
    m_index = index;
    return true;
}

std::optional<OutputLayerBeginFrameInfo> AnlandEglLayer::doBeginFrame()
{
    m_backend->openglContext()->makeCurrent();

    anland_de_backend *present = m_backend->backend()->present();
    anland_de_target_t target = {};
    if (anland_de_backend_get_writable_target(present, &target) != 0) {
        return std::nullopt;
    }

    if (!m_haveTarget || target.generation != m_generation || target.index != m_index || !m_framebuffer) {
        if (!importTarget(target.index)) {
            return std::nullopt;
        }
        m_generation = target.generation;
        m_haveTarget = true;
    }

    return OutputLayerBeginFrameInfo{
        .renderTarget = RenderTarget(m_framebuffer.get()),
        .repaint = Region::infinite(),
    };
}

bool AnlandEglLayer::doEndFrame(const Region &renderedDeviceRegion, const Region &damagedDeviceRegion, OutputFrame *frame)
{
    Q_UNUSED(renderedDeviceRegion);
    Q_UNUSED(damagedDeviceRegion);
    Q_UNUSED(frame);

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
    return anland_de_backend_present(present) == 0;
}

DrmDevice *AnlandEglLayer::scanoutDevice() const
{
    return nullptr;
}

QHash<uint32_t, QList<uint64_t>> AnlandEglLayer::supportedDrmFormats() const
{
    return {};
}

void AnlandEglLayer::releaseBuffers()
{
    m_framebuffer.reset();
    m_texture.reset();
    m_haveTarget = false;
}

} // namespace KWin
