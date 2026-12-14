/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "anland_output.h"
#include "anland_backend.h"

#include "core/outputconfiguration.h"
#include "core/outputlayer.h"
#include "core/renderbackend.h"
#include "core/renderloop.h"
#include "utils/common.h"
#include "utils/softwarevsyncmonitor.h"

extern "C" {
#include <anland_de_backend.h>
}

namespace KWin
{

AnlandOutput::AnlandOutput(AnlandBackend *backend, const QSize &pixelSize, uint32_t refreshMhz)
    : BackendOutput()
    , m_backend(backend)
    , m_renderLoop(std::make_unique<RenderLoop>(this))
    , m_vsyncMonitor(SoftwareVsyncMonitor::create())
{
    connect(m_vsyncMonitor.get(), &VsyncMonitor::vblankOccurred, this, &AnlandOutput::vblank);

    setInformation(Information{
        .name = QStringLiteral("Anland-1"),
        .physicalSize = QSize(),
        .edid = Edid{},
        .capabilities = Capability::CustomModes,
        .panelOrientation = OutputTransform::Kind::Normal,
        .internal = true,
        .mstPath = QByteArray(),
    });

    const uint32_t refresh = refreshMhz ? refreshMhz : 60000;
    QList<std::shared_ptr<OutputMode>> modeList;
    modeList.push_back(std::make_shared<OutputMode>(pixelSize, refresh, OutputMode::Flag::Preferred));
    m_renderLoop->setRefreshRate(refresh);
    m_vsyncMonitor->setRefreshRate(refresh);
    setState(State{
        .position = QPoint(0, 0),
        .scale = 1.0,
        .modes = modeList,
        .currentMode = modeList.front(),
        .scaleSetting = 1.0,
    });
}

AnlandOutput::~AnlandOutput() = default;

bool AnlandOutput::hasPendingFrame() const
{
    return m_pendingCommitId != 0;
}

void AnlandOutput::frameSubmitted(uint64_t commitId)
{
    m_pendingCommitId = commitId;
    m_pendingCommitTimer.start();
}

void AnlandOutput::clearPendingFrame()
{
    m_pendingCommitId = 0;
    m_pendingCommitTimer.invalidate();
    m_frame.reset();
}

void AnlandOutput::notifyCommitPresented(uint64_t commitId, std::chrono::nanoseconds timestamp)
{
    if (commitId != m_pendingCommitId) {
        return;
    }
    const std::shared_ptr<OutputFrame> frame = std::move(m_frame);
    m_pendingCommitId = 0;
    m_pendingCommitTimer.invalidate();
    if (frame) {
        frame->presented(timestamp, PresentationMode::VSync);
    }
}

void AnlandOutput::notifyCommitDropped(uint64_t commitId)
{
    if (commitId == m_pendingCommitId) {
        clearPendingFrame();
    }
}

bool AnlandOutput::checkFrameStall()
{
    if (!m_pendingCommitId || !m_pendingCommitTimer.isValid() ||
        m_pendingCommitTimer.elapsed() < 1500) {
        return false;
    }

    ++m_stalledFrameCount;
    qCWarning(KWIN_CORE,
              "HuskWD frame stalled for %lld ms (count %u): consumer never acknowledged commit %llu; dropping session",
              static_cast<long long>(m_pendingCommitTimer.elapsed()), m_stalledFrameCount,
              static_cast<unsigned long long>(m_pendingCommitId));
    if (m_backend->present()) {
        anland_de_backend_drop_session(m_backend->present());
    }
    clearPendingFrame();
    return true;
}

RenderLoop *AnlandOutput::renderLoop() const
{
    return m_renderLoop.get();
}

bool AnlandOutput::testPresentation(const std::shared_ptr<OutputFrame> &frame)
{
    return true;
}

bool AnlandOutput::present(const QList<OutputLayer *> &layersToUpdate, const std::shared_ptr<OutputFrame> &frame)
{
    Q_UNUSED(layersToUpdate);
    m_frame = frame;
    if (m_pendingCommitId) {
        /* HuskWD accepts one frame in flight. Completion is reported by
         * PRESENTED/COMMIT_DROPPED, exactly like the proven Mutter backend;
         * a synthetic vblank here would let KWin outrun the consumer. */
        if (!m_pendingCommitTimer.isValid()) {
            m_pendingCommitTimer.start();
        }
        return true;
    }

    /* Fallback for a backend frame that did not submit through HuskWD. */
    m_vsyncMonitor->arm();
    return true;
}

void AnlandOutput::applyChanges(const OutputConfiguration &config)
{
    auto props = config.constChangeSet(this);
    if (!props) {
        return;
    }
    Q_EMIT aboutToChange(props.get());

    State next = m_state;
    next.enabled = props->enabled.value_or(m_state.enabled);
    next.transform = props->transform.value_or(m_state.transform);
    next.position = props->pos.value_or(m_state.position);
    next.scale = props->scale.value_or(m_state.scale);
    next.scaleSetting = props->scaleSetting.value_or(m_state.scaleSetting);
    next.desiredModeSize = props->desiredModeSize.value_or(m_state.desiredModeSize);
    next.desiredModeRefreshRate = props->desiredModeRefreshRate.value_or(m_state.desiredModeRefreshRate);
    next.currentMode = props->mode.value_or(m_state.currentMode).lock();
    if (!next.currentMode) {
        next.currentMode = next.modes.front();
    }
    next.uuid = props->uuid.value_or(m_state.uuid);
    next.replicationSource = props->replicationSource.value_or(m_state.replicationSource);
    next.priority = props->priority.value_or(m_state.priority);
    next.deviceOffset = props->deviceOffset.value_or(m_state.deviceOffset);

    setState(next);
    m_renderLoop->setRefreshRate(next.currentMode->refreshRate());
    m_vsyncMonitor->setRefreshRate(next.currentMode->refreshRate());

    Q_EMIT changed();
}

void AnlandOutput::vblank(std::chrono::nanoseconds timestamp)
{
    if (m_frame) {
        m_frame->presented(timestamp, PresentationMode::VSync);
        m_frame.reset();
    }
    m_pendingCommitId = 0;
    m_pendingCommitTimer.invalidate();
}

void AnlandOutput::setOutputLayer(std::unique_ptr<OutputLayer> &&layer)
{
    m_layer = std::move(layer);
}

OutputLayer *AnlandOutput::outputLayer() const
{
    return m_layer.get();
}

void AnlandOutput::setRefreshRate(uint32_t refreshMhz)
{
    if (refreshMhz < 1000 || refreshMhz > 1000000) {
        return;
    }
    const QSize pixelSize = m_state.currentMode ? m_state.currentMode->size() : QSize();
    if (pixelSize.isEmpty() || (m_state.currentMode && m_state.currentMode->refreshRate() == refreshMhz)) {
        return;
    }

    /* The Android display can switch between 60 and 120 Hz while the session
     * stays alive. Update the advertised OutputMode as well as RenderLoop;
     * otherwise KWin repaints at one cadence while SurfaceFlinger scans at
     * another, and the same frame lands after 1, 2 or 3 vsyncs. */
    auto mode = std::make_shared<OutputMode>(pixelSize, refreshMhz, OutputMode::Flag::Preferred);
    State next = m_state;
    next.modes = {mode};
    next.currentMode = mode;
    setState(next);
    m_renderLoop->setRefreshRate(refreshMhz);
    m_vsyncMonitor->setRefreshRate(refreshMhz);
    Q_EMIT changed();
}

void AnlandOutput::setPixelSize(const QSize &pixelSize)
{
    if (pixelSize.isEmpty() || (m_state.currentMode && m_state.currentMode->size() == pixelSize)) {
        return;
    }

    const uint32_t refresh = m_state.currentMode ? m_state.currentMode->refreshRate() : 60000;
    auto mode = std::make_shared<OutputMode>(pixelSize, refresh, OutputMode::Flag::Preferred);
    State next = m_state;
    next.modes = {mode};
    next.currentMode = mode;
    next.desiredModeSize = pixelSize;
    setState(next);
    m_renderLoop->setRefreshRate(refresh);
    m_vsyncMonitor->setRefreshRate(refresh);
    Q_EMIT changed();
}

} // namespace KWin
