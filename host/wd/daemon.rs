//! 把上游 `libdisplay_daemon` 跑在本进程里（GPL-3.0 组件）。
//!
//! 为什么不让 daemon 单独跑：daemon 只搬 fd，不碰显示；把它放进 App 进程就
//! 不需要 root、不需要多一个二进制，guest 里的生产者照样通过 rootfs 下的
//! socket 路径连上来（同一个 network namespace）。

use core::ffi::{c_char, c_int};
use std::ffi::CString;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;

#[repr(C)]
pub struct daemon_ctx {
    _private: [u8; 0],
}

extern "C" {
    fn daemon_create(out: *mut *mut daemon_ctx, sock_path: *const c_char) -> c_int;
    fn daemon_run(ctx: *mut daemon_ctx);
    fn daemon_stop(ctx: *mut daemon_ctx);
    fn daemon_destroy(ctx: *mut daemon_ctx);
}

struct Handle(*mut daemon_ctx);
unsafe impl Send for Handle {}
unsafe impl Sync for Handle {}

pub struct Daemon {
    handle: Arc<Handle>,
    running: Arc<AtomicBool>,
}

impl Daemon {
    /// 在 `socket_path` 上监听（guest 视角的绝对路径，必须落在 rootfs 里）。
    pub fn spawn(socket_path: &str) -> Option<Daemon> {
        let path = CString::new(socket_path).ok()?;
        let mut raw: *mut daemon_ctx = core::ptr::null_mut();
        let rc = unsafe { daemon_create(&mut raw, path.as_ptr()) };
        if rc != 0 || raw.is_null() {
            return None;
        }
        let handle = Arc::new(Handle(raw));
        let running = Arc::new(AtomicBool::new(true));

        let h = Arc::clone(&handle);
        std::thread::Builder::new()
            .name("husk-wd-daemon".into())
            .spawn(move || unsafe { daemon_run(h.0) })
            .ok()?;

        Some(Daemon { handle, running })
    }
}

impl Drop for Daemon {
    fn drop(&mut self) {
        if self.running.swap(false, Ordering::SeqCst) {
            unsafe {
                daemon_stop(self.handle.0);
                daemon_destroy(self.handle.0);
            }
        }
    }
}
