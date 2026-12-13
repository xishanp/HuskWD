/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later

    Input path for the HuskWD display socket. KWin receives the same evdev-like
    events Mutter consumes; no libinput, DRM node or synthetic Wayland client is
    involved.
*/
#pragma once

#include "core/inputbackend.h"
#include "core/inputdevice.h"

#include <QElapsedTimer>
#include <QSet>
#include <QTimer>

#include <chrono>
#include <cstdint>

struct anland_device_input;
struct anland_device;

namespace KWin
{

class AnlandBackend;

class AnlandInputDevice : public InputDevice
{
    Q_OBJECT

public:
    explicit AnlandInputDevice(QObject *parent = nullptr);

    QString name() const override;
    bool isEnabled() const override;
    void setEnabled(bool enabled) override;
    bool isKeyboard() const override;
    bool isPointer() const override;
    bool isTouchpad() const override;
    bool isTouch() const override;
    bool isTabletTool() const override;
    bool isTabletPad() const override;
    bool isTabletModeSwitch() const override;
    bool isLidSwitch() const override;

private:
    bool m_enabled = true;
};

class AnlandInputBackend : public InputBackend
{
    Q_OBJECT

public:
    explicit AnlandInputBackend(AnlandBackend *backend, QObject *parent = nullptr);

    void initialize() override;

private:
    void poll();
    void updateRenderableState();
    void dispatch(anland_device *device, const anland_device_input &event);
    void commitTextInput(const QString &text);
    std::chrono::microseconds timestamp() const;

    AnlandBackend *const m_backend;
    AnlandInputDevice *m_device = nullptr;
    QTimer m_pollTimer;
    QElapsedTimer m_clock;
    QSet<quint32> m_pressedKeys;
    QSet<quint32> m_pressedButtons;
    QSet<qint32> m_activeTouches;
    quint32 m_pollTicks = 0;
    uint64_t m_lastTargetGeneration = 0;
    uint32_t m_lastTargetIndex = 0;
    bool m_haveTarget = false;
};

} // namespace KWin
