//! `libdisplay_consumer` 的安全封装（GPL-3.0 组件，见 LICENSE-WD-GPL-3.0）。

use super::ffi;
use core::ffi::{c_int, CStr};
use std::ptr::NonNull;

pub struct Consumer {
    ctx: NonNull<ffi::display_ctx>,
}

// display_ctx 内部用两把互斥锁保护状态，并按文档允许跨线程调用
// （渲染线程 select/refresh、事件线程 poll_output_event、输入线程 push_input_event）。
unsafe impl Send for Consumer {}
unsafe impl Sync for Consumer {}

impl Consumer {
    /// 连接 guest 里的 anland daemon。路径是 guest 视角的 socket 绝对路径。
    pub fn connect(socket_path: &CStr) -> Option<Self> {
        let mut raw: *mut ffi::display_ctx = core::ptr::null_mut();
        let rc = unsafe { ffi::connect_to_deamon(&mut raw, socket_path.as_ptr()) };
        if rc != 0 || raw.is_null() {
            return None;
        }
        NonNull::new(raw).map(|ctx| Consumer { ctx })
    }

    pub fn set_screen_info(&self, w: u32, h: u32, format: u32, refresh_hz: u32) -> bool {
        unsafe { ffi::set_screen_info(self.ctx.as_ptr(), w, h, format, refresh_hz) == 0 }
    }

    /// 把宿主分配的 dma-buf 交给 daemon。`fds` 与 `infos` 等长，最多 `MAX_BUFS` 个。
    pub fn push_buffers(&self, fds: &[c_int], infos: &[ffi::BufInfo]) -> bool {
        if fds.is_empty() || fds.len() != infos.len() || fds.len() > ffi::MAX_BUFS {
            return false;
        }
        unsafe {
            ffi::push_dmabufs(
                self.ctx.as_ptr(),
                fds.as_ptr(),
                infos.as_ptr(),
                fds.len() as c_int,
            ) == 0
        }
    }

    /// 让 guest 渲染到第 `idx` 个缓冲。
    pub fn select(&self, idx: usize) -> bool {
        unsafe { ffi::select_dmabuf(self.ctx.as_ptr(), idx as c_int) == 0 }
    }

    /// 等 guest 渲染完，返回 fence fd（`>= 0` 有效，`-1` 表示「已就绪」）。
    /// 返回 `None` 表示通道已断（调用方应重建连接）。
    pub fn refresh_done(&self) -> Option<c_int> {
        let rc = unsafe { ffi::refresh_done(self.ctx.as_ptr()) };
        // 协议：>0 是 fence fd；0/-1 都可能出现（无 fence 时是 -1），
        // 只有 enter_fallback 才会返回 -1，这里按「-1 = 就绪」处理。
        Some(rc)
    }

    pub fn push_input(&self, ev: &ffi::InputEvent) -> bool {
        unsafe { ffi::push_input_event(self.ctx.as_ptr(), ev) == 0 }
    }
}

impl Drop for Consumer {
    fn drop(&mut self) {
        unsafe { ffi::disconnect(self.ctx.as_ptr()) }
    }
}
