/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "core/outputlayer.h"

#include <array>
#include <memory>

namespace KWin
{

class AnlandEglBackend;
class GLFramebuffer;
class GLTexture;

class AnlandEglLayer : public OutputLayer
{
public:
    AnlandEglLayer(BackendOutput *output, AnlandEglBackend *backend);
    ~AnlandEglLayer() override;

    std::optional<OutputLayerBeginFrameInfo> doBeginFrame() override;
    bool doEndFrame(const Region &renderedDeviceRegion, const Region &damagedDeviceRegion, OutputFrame *frame) override;

    DrmDevice *scanoutDevice() const override;
    QHash<uint32_t, QList<uint64_t>> supportedDrmFormats() const override;

    void releaseBuffers() override;

private:
    struct Target {
        std::shared_ptr<GLTexture> texture;
        std::unique_ptr<GLFramebuffer> framebuffer;
        uint32_t width = 0;
        uint32_t height = 0;
    };

    bool importTargets(uint64_t generation, uint32_t count);
    bool importTargetSlot(uint32_t index);

    AnlandEglBackend *const m_backend;
    std::array<Target, 20> m_targets;
    uint64_t m_generation = 0;
    uint32_t m_index = 0;
    uint32_t m_count = 0;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    bool m_haveTarget = false;
};

} // namespace KWin
