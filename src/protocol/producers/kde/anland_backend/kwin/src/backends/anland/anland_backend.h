/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later

    Output backend for the HuskWD presentation chain. It does NOT touch DRM:
    the Android consumer owns the buffers, the backend renders into them and
    hands the frame back through anland_de_backend.
*/
#pragma once

#include "core/outputbackend.h"

#include <memory>

struct anland_de_backend;

namespace KWin
{

class AnlandOutput;
class AnlandEglBackend;
class EglDisplay;
class DrmDevice;

class KWIN_EXPORT AnlandBackend : public OutputBackend
{
    Q_OBJECT
public:
    explicit AnlandBackend(QObject *parent = nullptr);
    ~AnlandBackend() override;

    bool initialize() override;
    std::unique_ptr<EglBackend> createOpenGLBackend() override;
    std::unique_ptr<InputBackend> createInputBackend() override;
    EglDisplay *sceneEglDisplayObject() const override;
    QList<CompositingType> supportedCompositors() const override;
    QList<BackendOutput *> outputs() const override;
    QString supportInformation() const override;

    void setEglDisplay(std::unique_ptr<EglDisplay> &&display);

    anland_de_backend *present() const;
    DrmDevice *drmDevice() const;
    uint64_t layerId() const;
    AnlandOutput *output() const;
    void setOutputGeometry(const QSize &pixelSize);
    void attachAudio();
    void detachAudio();

private:
    std::unique_ptr<EglDisplay> m_eglDisplay;
    anland_de_backend *m_present = nullptr;
    std::unique_ptr<DrmDevice> m_drmDevice;
    AnlandOutput *m_output = nullptr;
    uint64_t m_layerId = 0;
};

} // namespace KWin
