//! Anland(WD) 协议的 C ABI 镜像。
//!
//! 这些类型必须和 `src/protocol/.../common/protocol.h` 逐字节一致：
//! C 侧全部是 `__attribute__((packed))`，所以 Rust 侧用 `repr(C, packed)`。
//! 结构一旦对不上，表现是「画面错位/输入乱跳」而不是编译错误，改这里必须同步
//! 改 protocol.h，并跑 `audit-wd-bundle`。

#![allow(non_camel_case_types)]

use core::ffi::c_int;

/// `MAX_BUFS`：协议固定 8 个环形槽。
pub const MAX_BUFS: usize = 8;

/// 协议约定的像素格式：1 = ABGR8888（与 Android `AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM` 同值）。
pub const PIXEL_FORMAT_ABGR8888: u32 = 1;

/// `DRM_FORMAT_MOD_LINEAR`：anland 后端只接受线性缓冲。
pub const DRM_FORMAT_MOD_LINEAR: u64 = 0;

/// 输入事件类型（`INPUT_TYPE_*`）。
pub const INPUT_TYPE_TOUCH: u32 = 1;
pub const INPUT_TYPE_KEY: u32 = 2;
pub const INPUT_TYPE_POINTER_MOTION: u32 = 3;
pub const INPUT_TYPE_POINTER_BUTTON: u32 = 4;
pub const INPUT_TYPE_POINTER_AXIS: u32 = 5;
pub const INPUT_TYPE_TOUCH_FRAME: u32 = 6;
pub const INPUT_TYPE_DISPLAY_REFRESH: u32 = 7;
pub const INPUT_TYPE_CLIPBOARD: u32 = 8;
pub const INPUT_TYPE_TEXT_INPUT: u32 = 9;
pub const INPUT_TYPE_ACTION: u32 = 10;
pub const INPUT_TYPE_RESOURCE: u32 = 11;
pub const INPUT_TYPE_RESOURCE_INVALID: u32 = 12;
pub const INPUT_TYPE_TABLET_TOOL: u32 = 13;
pub const INPUT_TYPE_TABLET_POSITION: u32 = 14;
pub const INPUT_TYPE_TABLET_TILT: u32 = 15;
pub const INPUT_TYPE_TABLET_FRAME: u32 = 16;

/// `struct OutputEvent`：4 字节类型 + 16 字节 union。
#[repr(C, packed)]
#[derive(Clone, Copy)]
pub struct OutputEvent {
    pub ty: u32,
    pub payload: [u8; 16],
}

/// 触摸动作（`INPUT_ACTION_*`）。
pub const INPUT_ACTION_DOWN: i32 = 0;
pub const INPUT_ACTION_UP: i32 = 1;
pub const INPUT_ACTION_MOVE: i32 = 2;

#[repr(C, packed)]
#[derive(Clone, Copy, Debug)]
pub struct BufInfo {
    pub stride: u32,
    pub width: u32,
    pub height: u32,
    pub format: u32,
    pub modifier: u64,
    pub offset: u32,
}

impl BufInfo {
    pub fn linear(stride: u32, width: u32, height: u32, format: u32) -> Self {
        BufInfo {
            stride,
            width,
            height,
            format,
            modifier: DRM_FORMAT_MOD_LINEAR,
            offset: 0,
        }
    }
}

#[repr(C, packed)]
#[derive(Clone, Copy, Debug, Default)]
pub struct ScreenInfo {
    pub width: u32,
    pub height: u32,
    pub format: u32,
    pub refresh: u32,
}

/// `struct InputEvent`：4 字节类型 + 16 字节 union。
/// union 里最大成员是 touch / tablet_position（4 个 4 字节字段），所以是 16。
#[repr(C, packed)]
#[derive(Clone, Copy)]
pub struct InputEvent {
    pub ty: u32,
    pub payload: [u8; 16],
}

impl InputEvent {
    pub fn touch(action: i32, x: f32, y: f32, pointer_id: i32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&action.to_ne_bytes());
        payload[4..8].copy_from_slice(&x.to_ne_bytes());
        payload[8..12].copy_from_slice(&y.to_ne_bytes());
        payload[12..16].copy_from_slice(&pointer_id.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TOUCH, payload }
    }

    pub fn key(action: i32, keycode: i32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&action.to_ne_bytes());
        payload[4..8].copy_from_slice(&keycode.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_KEY, payload }
    }

    pub fn pointer_motion(x: f32, y: f32, dx: f32, dy: f32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&x.to_ne_bytes());
        payload[4..8].copy_from_slice(&y.to_ne_bytes());
        payload[8..12].copy_from_slice(&dx.to_ne_bytes());
        payload[12..16].copy_from_slice(&dy.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_POINTER_MOTION, payload }
    }

    pub fn pointer_button(button: u32, pressed: bool) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&button.to_ne_bytes());
        payload[4..8].copy_from_slice(&(pressed as i32).to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_POINTER_BUTTON, payload }
    }

    pub fn pointer_axis(axis: u32, value: f32, discrete: i32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&axis.to_ne_bytes());
        payload[4..8].copy_from_slice(&value.to_ne_bytes());
        payload[8..12].copy_from_slice(&discrete.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_POINTER_AXIS, payload }
    }

    pub fn display_refresh(refresh_mhz: u32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&refresh_mhz.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_DISPLAY_REFRESH, payload }
    }

    pub fn clipboard(size: u32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&size.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_CLIPBOARD, payload }
    }

    pub fn text_input(size: u32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&size.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TEXT_INPUT, payload }
    }

    pub fn action(action: u32, value: i32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&action.to_ne_bytes());
        payload[4..8].copy_from_slice(&value.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_ACTION, payload }
    }

    pub fn tablet_tool(tool_id: u32, tool_type: u32, caps: u32, device_id: u32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&tool_id.to_ne_bytes());
        payload[4..8].copy_from_slice(&tool_type.to_ne_bytes());
        payload[8..12].copy_from_slice(&caps.to_ne_bytes());
        payload[12..16].copy_from_slice(&device_id.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TABLET_TOOL, payload }
    }

    pub fn tablet_position(tool_id: u32, x: f32, y: f32, pressure: f32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&tool_id.to_ne_bytes());
        payload[4..8].copy_from_slice(&x.to_ne_bytes());
        payload[8..12].copy_from_slice(&y.to_ne_bytes());
        payload[12..16].copy_from_slice(&pressure.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TABLET_POSITION, payload }
    }

    pub fn tablet_tilt(tool_id: u32, tilt_x: f32, tilt_y: f32, distance: f32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&tool_id.to_ne_bytes());
        payload[4..8].copy_from_slice(&tilt_x.to_ne_bytes());
        payload[8..12].copy_from_slice(&tilt_y.to_ne_bytes());
        payload[12..16].copy_from_slice(&distance.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TABLET_TILT, payload }
    }

    pub fn tablet_frame(tool_id: u32, flags: u32, buttons: u32, time_msec: u32) -> Self {
        let mut payload = [0u8; 16];
        payload[0..4].copy_from_slice(&tool_id.to_ne_bytes());
        payload[4..8].copy_from_slice(&flags.to_ne_bytes());
        payload[8..12].copy_from_slice(&buttons.to_ne_bytes());
        payload[12..16].copy_from_slice(&time_msec.to_ne_bytes());
        InputEvent { ty: INPUT_TYPE_TABLET_FRAME, payload }
    }

    pub fn empty(ty: u32) -> Self {
        InputEvent { ty, payload: [0u8; 16] }
    }
}

/// `struct display_ctx` 是不透明句柄。
#[repr(C)]
pub struct display_ctx {
    _private: [u8; 0],
}

extern "C" {
    pub fn connect_to_deamon(ctx: *mut *mut display_ctx, socket_path: *const core::ffi::c_char) -> c_int;
    pub fn disconnect(ctx: *mut display_ctx);
    pub fn set_screen_info(ctx: *mut display_ctx, width: u32, height: u32, format: u32, refresh: u32) -> c_int;
    pub fn push_dmabufs(
        ctx: *mut display_ctx,
        fds: *const c_int,
        infos: *const BufInfo,
        count: c_int,
    ) -> c_int;
    pub fn select_dmabuf(ctx: *mut display_ctx, idx: c_int) -> c_int;
    pub fn refresh_done(ctx: *mut display_ctx) -> c_int;
    pub fn push_input_event(ctx: *mut display_ctx, event: *const InputEvent) -> c_int;
    pub fn get_data_fd(ctx: *mut display_ctx) -> c_int;
    pub fn push_input_event_with_length(
        ctx: *mut display_ctx,
        event: *const InputEvent,
        payload: *mut core::ffi::c_void,
        size: usize,
    ) -> c_int;
    pub fn poll_output_event(ctx: *mut display_ctx, event: *mut OutputEvent, timeout_ms: c_int) -> c_int;
    pub fn set_fallback_callback(
        ctx: *mut display_ctx,
        cb: Option<unsafe extern "C" fn(*mut core::ffi::c_void)>,
        userdata: *mut core::ffi::c_void,
    );
    pub fn set_exit_fallback_callback(
        ctx: *mut display_ctx,
        cb: Option<unsafe extern "C" fn(*mut core::ffi::c_void)>,
        userdata: *mut core::ffi::c_void,
    );
}
