/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "anland_backend.h"
#include "anland_egl_backend.h"
#include "anland_input_backend.h"
#include "anland_output.h"

#include "core/backendoutput.h"
#include "core/drmdevice.h"
#include "opengl/egldisplay.h"

#include <QByteArray>
#include <QThread>

#include <sys/stat.h>
#include <unistd.h>

extern "C" {
#include <anland_audio.h>
#include <anland_de_backend.h>
#include <anland_device.h>
}

namespace KWin
{

AnlandBackend::AnlandBackend(QObject *parent)
    : OutputBackend(parent)
{
}

AnlandBackend::~AnlandBackend()
{
    anland_audio_stop();
    if (m_present) {
        anland_de_backend_destroy(m_present);
        m_present = nullptr;
    }
}

bool AnlandBackend::initialize()
{
    anland_de_backend_config_t config = {};
    const QByteArray socketPath = qgetenv("ANLAND_SOCKET");
    config.present.endpoint = socketPath.isEmpty() ? nullptr : socketPath.constData();
    /* The consumer may attach after KWin starts; the target signal arrives later. */
    config.present.defer_connector = true;
    config.name = "kwin-anland";

    /* The container exposes the real Mali DRM node. KWin needs it so that it
     * can advertise wl_drm / dma-buf feedback with a valid device id, and so
     * that GPU clients can allocate buffers this compositor can sample. */
    m_drmDevice = DrmDevice::open(QStringLiteral("/dev/dri/renderD128"));
    if (!m_drmDevice) {
        m_drmDevice = DrmDevice::open(QStringLiteral("/dev/dri/card0"));
    }

    m_present = anland_de_backend_create(&config);
    if (!m_present) {
        return false;
    }
    (void)anland_audio_start();

    /* KWin computes the workspace area once from the outputs it sees at start
     * up and does not recompute it for a later mode change. Creating the output
     * with a guessed geometry and correcting it later therefore leaves the
     * workspace stuck at the guessed size: windows cannot be moved into the
     * real area and input and rendering disagree. Wait for the consumer to
     * publish its real geometry instead, exactly like the proven Mutter path. */
    anland_device_output_t out = {};
    for (int attempt = 0; attempt < 200; ++attempt) {
        if (anland_de_backend_get_output(m_present, &out) == 0 && out.connected && out.width && out.height) {
            break;
        }
        out = {};
        QThread::msleep(50);
    }
    if (!out.width || !out.height) {
        qWarning("Anland: consumer did not publish output geometry, falling back");
        out.width = 2400;
        out.height = 1080;
        out.refresh_mhz = 60000;
    }

    const QSize pixelSize(out.width, out.height);
    m_output = new AnlandOutput(this, pixelSize, out.refresh_mhz ? out.refresh_mhz : 60000);
    anland_layer_desc_t desc = {};
    desc.kind = ANLAND_LAYER_NORMAL;
    desc.name = "kwin-desktop";
    desc.geometry = anland_rect_t{0, 0, static_cast<uint32_t>(pixelSize.width()), static_cast<uint32_t>(pixelSize.height())};
    desc.scale = 1;
    desc.z_order = 0;
    desc.opacity = 1.0f;
    desc.visible = true;
    if (anland_de_backend_add_window_desc(m_present, 1, &desc, &m_layerId) != 0) {
        return false;
    }
    return true;
}

std::unique_ptr<EglBackend> AnlandBackend::createOpenGLBackend()
{
    return std::make_unique<AnlandEglBackend>(this);
}

std::unique_ptr<InputBackend> AnlandBackend::createInputBackend()
{
    return std::make_unique<AnlandInputBackend>(this);
}

EglDisplay *AnlandBackend::sceneEglDisplayObject() const
{
    return m_eglDisplay.get();
}

void AnlandBackend::setEglDisplay(std::unique_ptr<EglDisplay> &&display)
{
    m_eglDisplay = std::move(display);
}

QList<CompositingType> AnlandBackend::supportedCompositors() const
{
    return {OpenGLCompositing};
}

QList<BackendOutput *> AnlandBackend::outputs() const
{
    return {m_output};
}

QString AnlandBackend::supportInformation() const
{
    return QStringLiteral("Anland (HuskWD dmabuf, no DRM)");
}

anland_de_backend *AnlandBackend::present() const
{
    return m_present;
}

DrmDevice *AnlandBackend::drmDevice() const
{
    return m_drmDevice.get();
}

uint64_t AnlandBackend::layerId() const
{
    return m_layerId;
}

AnlandOutput *AnlandBackend::output() const
{
    return m_output;
}

void AnlandBackend::attachAudio()
{
    if (m_present) {
        anland_audio_set_fd(anland_device_audio_fd(anland_de_backend_device(m_present)));
    }
}

void AnlandBackend::detachAudio()
{
    anland_audio_set_fd(-1);
}

void AnlandBackend::setOutputGeometry(const QSize &pixelSize)
{
    if (!m_output || !m_present || pixelSize.isEmpty()) {
        return;
    }
    m_output->setPixelSize(pixelSize);

    anland_layer_desc_t desc = {};
    desc.kind = ANLAND_LAYER_NORMAL;
    desc.name = "kwin-desktop";
    desc.geometry = anland_rect_t{0, 0, static_cast<uint32_t>(pixelSize.width()),
                                  static_cast<uint32_t>(pixelSize.height())};
    desc.scale = 1;
    desc.z_order = 0;
    desc.opacity = 1.0f;
    desc.visible = true;
    (void)anland_de_backend_update_window(m_present, 1, &desc);
}

} // namespace KWin
