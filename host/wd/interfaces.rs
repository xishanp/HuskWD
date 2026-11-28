//! 协议接口全集：与上游 anland `common/protocol.h` 一一对应，命名不改。
//!
//! 每一条都注明 X11（Lorie）那边做同一件事的调用，方便逐条对照。
//! 真机口径见 `docs/design/wd-defect-ledger.md`（W2/W10/W11/W15/W16）。

use super::ffi::{self, display_ctx, InputEvent};
use core::ffi::c_int;

/// Linux input 键码（对应 X11 侧 `InputStub.BUTTON_*`）。
pub const BTN_LEFT: u32 = 0x110;
pub const BTN_RIGHT: u32 = 0x111;
pub const BTN_MIDDLE: u32 = 0x112;
pub const AXIS_VERTICAL: u32 = 0;
pub const AXIS_HORIZONTAL: u32 = 1;
pub const ACTION_DOWN: i32 = 0;
pub const ACTION_UP: i32 = 1;
pub const ACTION_MOVE: i32 = 2;
/// 一格滚轮 = 10 个连续单位（clutter continuous scroll）。
pub const UNITS_PER_NOTCH: f32 = 10.0;

/// 显示信息。**刷新率单位按赫兹传入，发送时换成毫赫兹**（mutter 要求 ≥1000，W2）。
#[derive(Clone, Copy, Debug)]
pub struct ScreenInfo {
    pub width: u32,
    pub height: u32,
    pub format: u32,
    pub refresh_hz: u32,
}

impl ScreenInfo {
    pub fn refresh_mhz(&self) -> u32 {
        self.refresh_hz.saturating_mul(1000)
    }
}

/// `display_ctx` 的薄包装：方法名与上游 C 接口一致。
pub struct Interfaces {
    ctx: *mut display_ctx,
}

impl Interfaces {
    pub fn new(ctx: *mut display_ctx) -> Self {
        Self { ctx }
    }

    fn push(&self, ev: &InputEvent) -> c_int {
        unsafe { ffi::push_input_event(self.ctx, ev) }
    }

    /// `set_screen_info` — 对应 X11 `LorieView.setScreenSize` / headless size。
    pub fn set_screen_info(&self, info: &ScreenInfo) -> c_int {
        unsafe {
            ffi::set_screen_info(
                self.ctx,
                info.width,
                info.height,
                info.format,
                info.refresh_mhz(),
            )
        }
    }

    /// `push_dmabufs` — 宿主缓冲交给 producer；X11 对应 Surface 的 BufferQueue。
    pub fn push_dmabufs(&self, fds: *const c_int, infos: *const ffi::BufInfo, count: c_int) -> c_int {
        unsafe { ffi::push_dmabufs(self.ctx, fds, infos, count) }
    }

    /// `select_dmabuf` / `refresh_done` — 一帧的取用与归还。
    pub fn select_dmabuf(&self, idx: c_int) -> c_int {
        unsafe { ffi::select_dmabuf(self.ctx, idx) }
    }

    pub fn refresh_done(&self) -> c_int {
        unsafe { ffi::refresh_done(self.ctx) }
    }

    /// `INPUT_TYPE_TOUCH` — X11 `InputStub.sendTouchEvent`。
    pub fn touch(&self, action: i32, pointer_id: i32, x: f32, y: f32) -> c_int {
        let ev = InputEvent::touch(action, x, y, pointer_id);
        self.push(&ev)
    }

    /// `INPUT_TYPE_TOUCH_FRAME` — 一批触摸点提交。
    pub fn touch_frame(&self) -> c_int {
        let ev = InputEvent::empty(ffi::INPUT_TYPE_TOUCH_FRAME);
        self.push(&ev)
    }

    /// `INPUT_TYPE_KEY` — X11 `InputStub.sendKeyEvent`（evdev 键码）。
    pub fn key(&self, action: i32, keycode: i32) -> c_int {
        let ev = InputEvent::key(action, keycode);
        self.push(&ev)
    }

    /// `INPUT_TYPE_POINTER_MOTION` — 绝对位置 + 相对位移，缺一不可（W10）。
    pub fn pointer_motion(&self, x: f32, y: f32, dx: f32, dy: f32) -> c_int {
        let ev = InputEvent::pointer_motion(x, y, dx, dy);
        self.push(&ev)
    }

    /// `INPUT_TYPE_POINTER_BUTTON` — X11 `InputStub.sendMouseEvent(button, down)`。
    pub fn pointer_button(&self, button: u32, pressed: bool) -> c_int {
        let ev = InputEvent::pointer_button(button, pressed);
        self.push(&ev)
    }

    /// `INPUT_TYPE_POINTER_AXIS` — 连续值 + 整格数同发（W11）。
    pub fn pointer_axis(&self, axis: u32, value: f32, discrete: i32) -> c_int {
        let ev = InputEvent::pointer_axis(axis, value, discrete);
        self.push(&ev)
    }

    /// `INPUT_TYPE_DISPLAY_REFRESH` — X11 `LorieView.setFrameRate`。
    pub fn display_refresh(&self, refresh_hz: u32) -> c_int {
        let ev = InputEvent::display_refresh(refresh_hz.saturating_mul(1000));
        self.push(&ev)
    }

    /// `INPUT_TYPE_CLIPBOARD` — X11 剪贴板同步；载荷走 `push_input_event_with_length`。
    pub fn clipboard(&self, payload: &[u8]) -> c_int {
        let ev = InputEvent::clipboard(payload.len() as u32);
        unsafe {
            ffi::push_input_event_with_length(
                self.ctx,
                &ev,
                payload.as_ptr() as *mut core::ffi::c_void,
                payload.len(),
            )
        }
    }

    /// `INPUT_TYPE_TEXT_INPUT` — X11 IME 文本提交；载荷是 UTF-8。
    pub fn text_input(&self, utf8: &[u8]) -> c_int {
        let ev = InputEvent::text_input(utf8.len() as u32);
        unsafe {
            ffi::push_input_event_with_length(
                self.ctx,
                &ev,
                utf8.as_ptr() as *mut core::ffi::c_void,
                utf8.len(),
            )
        }
    }

    /// `INPUT_TYPE_ACTION` — 窗口动作（关闭 / 全屏等），X11 `EVENT_ACTION`。
    pub fn action(&self, action: u32, value: i32) -> c_int {
        let ev = InputEvent::action(action, value);
        self.push(&ev)
    }

    /// 平板/手写笔：`INPUT_TYPE_TABLET_TOOL` — X11 `sendStylusEvent` 的工具声明。
    pub fn tablet_tool(&self, tool_id: u32, tool_type: u32, caps: u32, device_id: u32) -> c_int {
        let ev = InputEvent::tablet_tool(tool_id, tool_type, caps, device_id);
        self.push(&ev)
    }

    /// `INPUT_TYPE_TABLET_POSITION`。
    pub fn tablet_position(&self, tool_id: u32, x: f32, y: f32, pressure: f32) -> c_int {
        let ev = InputEvent::tablet_position(tool_id, x, y, pressure);
        self.push(&ev)
    }

    /// `INPUT_TYPE_TABLET_TILT`。
    pub fn tablet_tilt(&self, tool_id: u32, tilt_x: f32, tilt_y: f32, distance: f32) -> c_int {
        let ev = InputEvent::tablet_tilt(tool_id, tilt_x, tilt_y, distance);
        self.push(&ev)
    }

    /// `INPUT_TYPE_TABLET_FRAME` — 一次硬件采样提交。
    pub fn tablet_frame(&self, tool_id: u32, flags: u32, buttons: u32, time_msec: u32) -> c_int {
        let ev = InputEvent::tablet_frame(tool_id, flags, buttons, time_msec);
        self.push(&ev)
    }
}
