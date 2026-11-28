//! Wayland(WD) 呈现链的宿主侧（GPL-3.0，见仓库根 `LICENSE-WD-GPL-3.0`）。
//!
//! 分工：
//!   * `ffi`     —— 与 `common/protocol.h` 逐字节对齐的 ABI；
//!   * `consumer`—— 上游 `libdisplay_consumer` 的薄封装（连接/推缓冲/选中/等 fence）；
//!   * `present` —— AHardwareBuffer 环形缓冲 + `ASurfaceTransaction_setBuffer` 上屏。
//!
//! 第一阶段的范围：**只做显示**。输入仍然走现有的 uinput → libinput 老路
//! （mutter 的 seat 会自己捡到），触摸/键盘先不接 anland 的 `push_input_event`。

pub mod consumer;
pub mod daemon;
pub mod ffi;
pub mod present;

use core::ffi::{c_int, c_void};
use std::ffi::CString;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant};

static RUNNING: AtomicBool = AtomicBool::new(false);

pub struct Status {
    pub connected: bool,
    pub buffers: usize,
    pub frames: u64,
}

/// 起 WD 呈现线程。`socket` 是 **guest 视角**的 daemon socket 路径。
///
/// 返回 false 表示环境不具备 WD（老设备缺 SurfaceControl 符号、或缓冲分配失败），
/// 调用方应退回原来的 X11 路径，而不是把用户丢在黑屏上。
pub fn start(window: *mut c_void, socket: &str, width: u32, height: u32, refresh_hz: u32) -> bool {
    if window.is_null() || !present::Presenter::claim_once() {
        return false;
    }
    let socket_path = socket.to_string();
    let socket = match CString::new(socket_path.clone()) {
        Ok(s) => s,
        Err(_) => return false,
    };
    // 自己起 daemon；起不来（socket 已被外部 daemon 占用）就继续，用别人的。
    let _daemon = daemon::Daemon::spawn(&socket_path);
    let host = match present::Presenter::new(window, width, height) {
        Some(h) => h,
        None => return false,
    };
    RUNNING.store(true, Ordering::SeqCst);

    std::thread::Builder::new()
        .name("husk-wd".into())
        .spawn(move || {
            let deadline = Instant::now() + Duration::from_secs(30);
            let mut cons = loop {
                if let Some(c) = consumer::Consumer::connect(&socket) {
                    break c;
                }
                if Instant::now() > deadline || !RUNNING.load(Ordering::SeqCst) {
                    return;
                }
                std::thread::sleep(Duration::from_millis(250));
            };

            if !cons.set_screen_info(width, height, ffi::PIXEL_FORMAT_ABGR8888, refresh_hz) {
                return;
            }
            let infos = host.infos();
            if !cons.push_buffers(host.fds(), &infos) {
                return;
            }

            let n = host.count();
            while RUNNING.load(Ordering::SeqCst) {
                for idx in 0..n {
                    if !cons.select(idx) {
                        continue;
                    }
                    // refresh_done 会阻塞到 guest 渲染完并给出 fence；
                    // 返回 -1 表示「已就绪、无 fence」。
                    let fence: c_int = cons.refresh_done().unwrap_or(-1);
                    host.present(idx, fence);
                    if fence >= 0 {
                        unsafe { close(fence) };
                    }
                }
            }
        })
        .map(|_| true)
        .unwrap_or(false)
}

pub fn stop() {
    RUNNING.store(false, Ordering::SeqCst);
}

extern "C" {
    fn close(fd: c_int) -> c_int;
}
