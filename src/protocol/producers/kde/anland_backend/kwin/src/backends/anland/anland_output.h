/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "core/backendoutput.h"

#include <memory>

namespace KWin
{

class AnlandBackend;
class OutputLayer;
class RenderLoop;
class SoftwareVsyncMonitor;

class AnlandOutput : public BackendOutput
{
    Q_OBJECT
public:
    AnlandOutput(AnlandBackend *backend, const QSize &pixelSize, uint32_t refreshMhz);
    ~AnlandOutput() override;

    RenderLoop *renderLoop() const override;
    bool testPresentation(const std::shared_ptr<OutputFrame> &frame) override;
    bool present(const QList<OutputLayer *> &layersToUpdate, const std::shared_ptr<OutputFrame> &frame) override;
    void applyChanges(const OutputConfiguration &config) override;

    void setOutputLayer(std::unique_ptr<OutputLayer> &&layer);
    OutputLayer *outputLayer() const;
    void setRefreshRate(uint32_t refreshMhz);
    void setPixelSize(const QSize &pixelSize);

private:
    void vblank(std::chrono::nanoseconds timestamp);

    AnlandBackend *m_backend;
    std::unique_ptr<RenderLoop> m_renderLoop;
    std::unique_ptr<SoftwareVsyncMonitor> m_vsyncMonitor;
    std::unique_ptr<OutputLayer> m_layer;
    std::shared_ptr<OutputFrame> m_frame;
};

} // namespace KWin
