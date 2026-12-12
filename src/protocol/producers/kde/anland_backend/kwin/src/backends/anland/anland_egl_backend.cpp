/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "anland_egl_backend.h"
#include "anland_backend.h"
#include "anland_egl_layer.h"
#include "anland_output.h"

#include "opengl/egldisplay.h"
#include "opengl/glutils.h"

#include <epoxy/egl.h>

namespace KWin
{

AnlandEglBackend::AnlandEglBackend(AnlandBackend *backend)
    : m_backend(backend)
{
}

AnlandEglBackend::~AnlandEglBackend()
{
    cleanup();
}

AnlandBackend *AnlandEglBackend::backend() const
{
    return m_backend;
}

bool AnlandEglBackend::initializeEgl()
{
    initClientExtensions();

    if (!m_backend->sceneEglDisplayObject()) {
        if (!hasClientExtension(QByteArrayLiteral("EGL_EXT_platform_base"))) {
            return false;
        }
        if (!hasClientExtension(QByteArrayLiteral("EGL_MESA_platform_surfaceless"))) {
            return false;
        }
        ::EGLDisplay display = eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
        if (display == EGL_NO_DISPLAY) {
            return false;
        }
        m_backend->setEglDisplay(EglDisplay::create(display));
    }

    auto display = m_backend->sceneEglDisplayObject();
    if (!display) {
        return false;
    }
    setEglDisplay(display);
    return true;
}

bool AnlandEglBackend::initRenderingContext()
{
    return createContext(EGL_NO_CONFIG_KHR) && openglContext()->makeCurrent();
}

void AnlandEglBackend::init()
{
    if (!initializeEgl()) {
        setFailed(QStringLiteral("Could not initialize surfaceless EGL"));
        return;
    }
    if (!initRenderingContext()) {
        setFailed(QStringLiteral("Could not initialize rendering context"));
        return;
    }
    if (checkGLError("Init")) {
        setFailed(QStringLiteral("Error during init of AnlandEglBackend"));
        return;
    }
    initWayland();

    const auto outputs = m_backend->outputs();
    for (BackendOutput *output : outputs) {
        addOutput(output);
    }
    connect(m_backend, &OutputBackend::outputAdded, this, &AnlandEglBackend::addOutput);
}

void AnlandEglBackend::addOutput(BackendOutput *output)
{
    openglContext()->makeCurrent();
    static_cast<AnlandOutput *>(output)->setOutputLayer(std::make_unique<AnlandEglLayer>(output, this));
}

DrmDevice *AnlandEglBackend::drmDevice() const
{
    return m_backend->drmDevice();
}

QList<OutputLayer *> AnlandEglBackend::compatibleOutputLayers(BackendOutput *output)
{
    return {static_cast<AnlandOutput *>(output)->outputLayer()};
}

void AnlandEglBackend::cleanupSurfaces()
{
    for (BackendOutput *output : m_backend->outputs()) {
        static_cast<AnlandOutput *>(output)->setOutputLayer(nullptr);
    }
}

} // namespace KWin
