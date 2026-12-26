/*
    KWin - anland backend
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "anland_input_backend.h"
#include "anland_backend.h"
#include "anland_output.h"
#include "core/outputlayer.h"
#include "core/renderloop.h"
#include "inputmethod.h"
#include "main.h"
#include "wayland/seat.h"
#include "wayland_server.h"

extern "C" {
#include <anland_de_backend.h>
#include <anland_device.h>
}

#include <cmath>
#include <unistd.h>

namespace KWin
{

AnlandInputDevice::AnlandInputDevice(QObject *parent)
    : InputDevice(parent)
{
}

QString AnlandInputDevice::name() const
{
    return QStringLiteral("HuskWD Anland virtual input");
}

bool AnlandInputDevice::isEnabled() const
{
    return m_enabled;
}

void AnlandInputDevice::setEnabled(bool enabled)
{
    m_enabled = enabled;
}

bool AnlandInputDevice::isKeyboard() const
{
    return true;
}

bool AnlandInputDevice::isPointer() const
{
    return true;
}

bool AnlandInputDevice::isTouchpad() const
{
    return false;
}

bool AnlandInputDevice::isTouch() const
{
    return true;
}

bool AnlandInputDevice::isTabletTool() const
{
    return false;
}

bool AnlandInputDevice::isTabletPad() const
{
    return false;
}

bool AnlandInputDevice::isTabletModeSwitch() const
{
    return false;
}

bool AnlandInputDevice::isLidSwitch() const
{
    return false;
}

AnlandInputBackend::AnlandInputBackend(AnlandBackend *backend, QObject *parent)
    : InputBackend(parent)
    , m_backend(backend)
{
    m_pollTimer.setTimerType(Qt::PreciseTimer);
    m_pollTimer.setInterval(4);
    connect(&m_pollTimer, &QTimer::timeout, this, &AnlandInputBackend::poll);
}

void AnlandInputBackend::initialize()
{
    m_device = new AnlandInputDevice(this);
    Q_EMIT deviceAdded(m_device);
    (void)anland_de_backend_reconnect(m_backend->present());
    (void)anland_de_backend_pump(m_backend->present(), 0);
    updateRenderableState();
    m_pollTimer.start();
}

std::chrono::microseconds AnlandInputBackend::timestamp() const
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch());
}

void AnlandInputBackend::poll()
{
    anland_de_backend *present = m_backend->present();
    ++m_pollTicks;
    if (!anland_present_connected(anland_de_backend_present_object(present)) &&
        (m_pollTicks % 25) == 0) {
        (void)anland_de_backend_reconnect(present);
    }
    // KWin receives the render target through this event loop. Pumping also
    // consumes the consumer's buffer-ready ACK; without it only one frame can
    // ever be handed off and the in-flight commit never retires.
    (void)anland_de_backend_pump(present, 0);

    // The scene queue has a hard capacity. Drain and retire events here rather
    // than letting BUFFER_RELEASED records accumulate for the session lifetime.
    for (int batch = 0; batch < 4; ++batch) {
        anland_scene_event_t events[ANLAND_SCENE_EVENT_QUEUE] = {};
        size_t count = 0;
        if (anland_de_backend_dispatch(present, events, ANLAND_SCENE_EVENT_QUEUE, &count) != 0) {
            break;
        }
        for (size_t i = 0; i < count; ++i) {
            switch (events[i].type) {
            case ANLAND_SCENE_EVENT_PRESENTED: {
                const uint64_t presentationNs = events[i].u.presented.presentation_ns;
                const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch());
                m_backend->output()->notifyCommitPresented(
                    events[i].commit_id,
                    presentationNs ? std::chrono::nanoseconds(presentationNs) : now);
                break;
            }
            case ANLAND_SCENE_EVENT_COMMIT_DROPPED:
                m_backend->output()->notifyCommitDropped(events[i].commit_id);
                break;
            case ANLAND_SCENE_EVENT_BUFFER_RELEASED:
                if (events[i].u.released.release_fence_fd >= 0) {
                    ::close(events[i].u.released.release_fence_fd);
                }
                break;
            default:
                break;
            }
        }
        if (count < ANLAND_SCENE_EVENT_QUEUE) {
            break;
        }
    }
    if (m_backend->output()->checkFrameStall()) {
        (void)anland_de_backend_reconnect(present);
    }
    updateRenderableState();

    anland_device *device = anland_de_backend_device(present);
    if (!device) {
        return;
    }

    // Drain a bounded batch so a burst cannot monopolize KWin's main loop.
    for (int i = 0; i < 128; ++i) {
        anland_device_input event = {};
        const int result = anland_device_poll_input(device, &event, 0);
        if (result <= 0) {
            break;
        }
        dispatch(device, event);
    }
}

void AnlandInputBackend::updateRenderableState()
{
    anland_de_backend *present = m_backend->present();
    anland_de_target_t target = {};
    if (anland_de_backend_get_target(present, &target) != 0) {
        if (m_haveTarget) {
            m_backend->detachAudio();
            m_haveTarget = false;
            m_lastTargetGeneration = 0;
            m_lastTargetIndex = 0;
        }
        return;
    }

    if (!m_haveTarget || target.generation != m_lastTargetGeneration) {
        m_backend->attachAudio();
    }

    /* Mutter marks the whole stage view dirty whenever a new consumer target is
     * published. Compare the slot identity so every publication schedules one
     * repaint, exactly as the proven Mutter backend does. */
    if (!m_haveTarget || target.generation != m_lastTargetGeneration || target.index != m_lastTargetIndex) {
        m_backend->output()->outputLayer()->addDeviceRepaint(Region::infinite());
        m_lastTargetGeneration = target.generation;
        m_lastTargetIndex = target.index;
        m_haveTarget = true;
    }
}

void AnlandInputBackend::commitTextInput(const QString &text)
{
    if (text.isEmpty()) {
        return;
    }

    /* One text path only: KWin already owns the way text reaches the focused
     * client - text-input v1/v2/v3, then its own Qt windows, then keysyms with
     * a temporary keymap for clients that have no text-input interface (that
     * last step is what makes CJK work outside Qt). The Mutter backend does the
     * same: it calls its existing text entry point instead of growing a second
     * one next to it. */
    if (InputMethod *inputMethod = kwinApp()->inputMethod()) {
        inputMethod->commitText(text);
    }
}

void AnlandInputBackend::dispatch(anland_device *device, const anland_device_input &event)
{
    if (!m_device || !m_device->isEnabled()) {
        return;
    }

    const auto time = timestamp();
    switch (event.type) {
    case ANLAND_DEVICE_IN_KEY:
        if (event.key.action == ANLAND_DEVICE_ACTION_DOWN) {
            const quint32 key = static_cast<quint32>(event.key.keycode);
            if (!m_pressedKeys.contains(key)) {
                m_pressedKeys.insert(key);
                Q_EMIT m_device->keyChanged(key, KeyboardKeyState::Pressed, time, m_device);
            }
        } else if (event.key.action == ANLAND_DEVICE_ACTION_UP) {
            const quint32 key = static_cast<quint32>(event.key.keycode);
            if (m_pressedKeys.remove(key)) {
                Q_EMIT m_device->keyChanged(key, KeyboardKeyState::Released, time, m_device);
            }
        }
        break;
    case ANLAND_DEVICE_IN_PTR_MOTION:
        if (std::isfinite(event.pointer_motion.x) && std::isfinite(event.pointer_motion.y)) {
            Q_EMIT m_device->pointerMotionAbsolute(
                QPointF(event.pointer_motion.x, event.pointer_motion.y), time, m_device);
        } else if (std::isfinite(event.pointer_motion.dx) && std::isfinite(event.pointer_motion.dy)) {
            const QPointF delta(event.pointer_motion.dx, event.pointer_motion.dy);
            Q_EMIT m_device->pointerMotion(delta, delta, time, m_device);
        }
        Q_EMIT m_device->pointerFrame(m_device);
        break;
    case ANLAND_DEVICE_IN_PTR_BUTTON: {
        const quint32 button = event.pointer_button.button;
        if (event.pointer_button.pressed) {
            if (!m_pressedButtons.contains(button)) {
                m_pressedButtons.insert(button);
                Q_EMIT m_device->pointerButtonChanged(button, PointerButtonState::Pressed, time, m_device);
            }
        } else if (m_pressedButtons.remove(button)) {
            Q_EMIT m_device->pointerButtonChanged(button, PointerButtonState::Released, time, m_device);
        }
        Q_EMIT m_device->pointerFrame(m_device);
        break;
    }
    case ANLAND_DEVICE_IN_PTR_AXIS: {
        const PointerAxis axis = event.pointer_axis.axis == 1 ? PointerAxis::Horizontal : PointerAxis::Vertical;
        Q_EMIT m_device->pointerAxisChanged(axis, event.pointer_axis.value,
            event.pointer_axis.discrete, PointerAxisSource::Continuous, false, time, m_device);
        Q_EMIT m_device->pointerFrame(m_device);
        break;
    }
    case ANLAND_DEVICE_IN_TOUCH: {
        const qint32 id = event.touch.pointer_id;
        const QPointF position(event.touch.x, event.touch.y);
        if (event.touch.action == ANLAND_DEVICE_ACTION_DOWN) {
            if (!m_activeTouches.contains(id)) {
                m_activeTouches.insert(id);
                Q_EMIT m_device->touchDown(id, position, time, m_device);
            }
        } else if (event.touch.action == ANLAND_DEVICE_ACTION_MOVE) {
            if (m_activeTouches.contains(id)) {
                Q_EMIT m_device->touchMotion(id, position, time, m_device);
            }
        } else if (event.touch.action == ANLAND_DEVICE_ACTION_UP) {
            if (m_activeTouches.remove(id)) {
                Q_EMIT m_device->touchUp(id, time, m_device);
            }
        }
        break;
    }
    case ANLAND_DEVICE_IN_TOUCH_FRAME:
        Q_EMIT m_device->touchFrame(m_device);
        break;
    case ANLAND_DEVICE_IN_DISPLAY_REFRESH:
        if (event.display.refresh_mhz >= 1000 &&
            event.display.refresh_mhz <= 1000000) {
            m_backend->output()->setRefreshRate(event.display.refresh_mhz);
        }
        break;
    case ANLAND_DEVICE_IN_TEXT_INPUT: {
        const uint32_t size = event.text_input.size;
        if (!device || size == 0 || size > ANLAND_DEVICE_MAX_PAYLOAD_SIZE) {
            break;
        }
        QByteArray payload(static_cast<int>(size), Qt::Uninitialized);
        if (anland_device_read_input(device, payload.data(), payload.size(), 100) != 1) {
            break;
        }
        if (payload.contains('\0')) {
            break;
        }
        const QString text = QString::fromUtf8(payload);
        if (text.toUtf8() != payload) {
            break;
        }
        commitTextInput(text);
        break;
    }
    default:
        break;
    }
}

} // namespace KWin
