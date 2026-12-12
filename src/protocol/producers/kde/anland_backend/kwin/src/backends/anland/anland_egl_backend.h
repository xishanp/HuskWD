/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "opengl/eglbackend.h"

namespace KWin
{

class AnlandBackend;

class AnlandEglBackend : public EglBackend
{
    Q_OBJECT
public:
    explicit AnlandEglBackend(AnlandBackend *backend);
    ~AnlandEglBackend() override;

    AnlandBackend *backend() const;

    void init() override;
    QList<OutputLayer *> compatibleOutputLayers(BackendOutput *output) override;
    DrmDevice *drmDevice() const override;

protected:
    void cleanupSurfaces() override;

private:
    bool initializeEgl();
    bool initRenderingContext();
    void addOutput(BackendOutput *output);

    AnlandBackend *const m_backend;
};

} // namespace KWin
