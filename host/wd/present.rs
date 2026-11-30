//! 宿主侧缓冲环 + 上屏（AHardwareBuffer → SurfaceControl）。
//!
//! 全部符号用 dlopen 解析：SurfaceControl / ASurfaceTransaction 是 API 29 起的
//! 公开 NDK 接口，而 APK 的 minSdk 更低，直接链接会在老设备上加载失败。

use super::ffi;
use core::ffi::{c_char, c_int, c_void};
use std::ffi::CString;
use std::sync::atomic::{AtomicBool, Ordering};

const RTLD_NOW: c_int = 2;

const AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM: u32 = 1;
// AHardwareBuffer 的 CPU 访问是「程度」字段，不是一个 bit：
// CPU_READ_MASK = 0xF，OFTEN = 3；CPU_WRITE_MASK = 0xF0，OFTEN = 0x30。
// 写成 1<<1 / 1<<5 会落到 RARELY，语义不对。
const USAGE_CPU_READ_OFTEN: u64 = 3;
const USAGE_CPU_WRITE_OFTEN: u64 = 3 << 4;
const USAGE_GPU_SAMPLED_IMAGE: u64 = 1 << 8;
const USAGE_GPU_FRAMEBUFFER: u64 = 1 << 9;

const RING: usize = 3;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct AhbDesc {
    pub width: u32,
    pub height: u32,
    pub layers: u32,
    pub format: u32,
    pub usage: u64,
    pub stride: u32,
    pub rfu0: u32,
    pub rfu1: u64,
}

type FnAllocate = unsafe extern "C" fn(*const AhbDesc, *mut *mut c_void) -> c_int;
type FnDescribe = unsafe extern "C" fn(*mut c_void, *mut AhbDesc);
type FnNativeHandle = unsafe extern "C" fn(*mut c_void) -> *const c_int;
type FnRelease = unsafe extern "C" fn(*mut c_void);
type FnCreateFromWindow = unsafe extern "C" fn(*mut c_void, *const c_char) -> *mut c_void;
type FnScRelease = unsafe extern "C" fn(*mut c_void);
type FnTxnCreate = unsafe extern "C" fn() -> *mut c_void;
type FnTxnSetBuffer = unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, c_int);
type FnTxnApply = unsafe extern "C" fn(*mut c_void);
type FnTxnDelete = unsafe extern "C" fn(*mut c_void);

struct Api {
    allocate: FnAllocate,
    describe: FnDescribe,
    native_handle: FnNativeHandle,
    release: FnRelease,
    sc_from_window: FnCreateFromWindow,
    sc_release: FnScRelease,
    txn_create: FnTxnCreate,
    txn_set_buffer: FnTxnSetBuffer,
    txn_apply: FnTxnApply,
    txn_delete: FnTxnDelete,
}

unsafe fn sym<T>(handle: *mut c_void, name: &[u8]) -> Option<T> {
    let p = dlsym(handle, name.as_ptr() as *const c_char);
    if p.is_null() {
        None
    } else {
        Some(core::mem::transmute_copy(&p))
    }
}

extern "C" {
    fn dlopen(filename: *const c_char, flag: c_int) -> *mut c_void;
    fn dlsym(handle: *mut c_void, symbol: *const c_char) -> *mut c_void;
    fn readlink(path: *const c_char, buf: *mut c_char, bufsiz: usize) -> isize;
}

/// `native_handle_t` 里这个 fd 是不是像素 dma-buf。
///
/// MTK 的 gralloc 给 3 个 fd：`data[0]` 是 `anon_inode:gralloc_extra`（size 0），
/// `data[1]` 才是 `/dmabuf:`。高通的 gralloc 只给 1 个 fd。写死下标在两平台上
/// 不能同时成立，所以按 readlink 认，取不到再退回 `data[1]`、再退回 `data[0]`。
/// 上游 `Mali_Termux-WSI` 的 `libgbm_ahb.c: gbm_bo_get_fd` 用的是同一判据。
unsafe fn is_pixel_dmabuf(fd: c_int) -> bool {
    let s = format!("/proc/self/fd/{}", fd);
    let b = s.as_bytes();
    let mut path = [0u8; 64];
    if b.len() >= path.len() {
        return false;
    }
    path[..b.len()].copy_from_slice(b);
    let mut link = [0u8; 256];
    let n = readlink(
        path.as_ptr() as *const c_char,
        link.as_mut_ptr() as *mut c_char,
        link.len() - 1,
    );
    if n <= 0 {
        return false;
    }
    link[..n as usize].starts_with(b"/dmabuf")
}

/// 从 `native_handle_t` 里挑出像素 dma-buf 的 fd。返回原始 fd，不做 dup。
unsafe fn pixel_fd(native: *const c_int) -> c_int {
    let num_fds = *native.add(1);
    if num_fds < 1 {
        return -1;
    }
    for i in 0..num_fds {
        let fd = *native.add(3 + i as isize);
        if fd >= 0 && is_pixel_dmabuf(fd) {
            return fd;
        }
    }
    if num_fds > 1 {
        let fd = *native.add(4);
        if fd >= 0 {
            return fd;
        }
    }
    *native.add(3)
}

impl Api {
    fn load() -> Option<Api> {
        unsafe {
            let libandroid = dlopen(b"libandroid.so\0".as_ptr() as *const c_char, RTLD_NOW);
            let libnativewindow = dlopen(b"libnativewindow.so\0".as_ptr() as *const c_char, RTLD_NOW);
            if libandroid.is_null() {
                return None;
            }
            let hw = if libnativewindow.is_null() { libandroid } else { libnativewindow };
            Some(Api {
                allocate: sym(hw, b"AHardwareBuffer_allocate\0")?,
                describe: sym(hw, b"AHardwareBuffer_describe\0")?,
                native_handle: sym(hw, b"AHardwareBuffer_getNativeHandle\0")?,
                release: sym(hw, b"AHardwareBuffer_release\0")?,
                sc_from_window: sym(libandroid, b"ASurfaceControl_createFromWindow\0")?,
                sc_release: sym(libandroid, b"ASurfaceControl_release\0")?,
                txn_create: sym(libandroid, b"ASurfaceTransaction_create\0")?,
                txn_set_buffer: sym(libandroid, b"ASurfaceTransaction_setBuffer\0")?,
                txn_apply: sym(libandroid, b"ASurfaceTransaction_apply\0")?,
                txn_delete: sym(libandroid, b"ASurfaceTransaction_delete\0")?,
            })
        }
    }
}

pub struct Presenter {
    api: Api,
    bufs: Vec<*mut c_void>,
    fds: Vec<c_int>,
    surface: *mut c_void,
    txn: *mut c_void,
    desc: AhbDesc,
}

// 这些裸指针只在呈现线程里被使用（Presenter 由 start() move 进那条线程），
// 生命周期由 Drop 保证在同一个线程结束。
unsafe impl Send for Presenter {}

static STARTED: AtomicBool = AtomicBool::new(false);

impl Presenter {
    /// 分配 `RING` 个 dma-buf 可导出的 AHardwareBuffer，并挂到 `window` 之上。
    pub fn new(window: *mut c_void, width: u32, height: u32) -> Option<Presenter> {
        let api = Api::load()?;
        let desc = AhbDesc {
            width,
            height,
            layers: 1,
            format: AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM,
            // CPU 标志位是刻意的：gralloc 只有在对 CPU 可见时才给线性布局，
            // 而 anland 后端只接受 DRM_FORMAT_MOD_LINEAR。这块要在真机上验证。
            usage: USAGE_GPU_SAMPLED_IMAGE | USAGE_GPU_FRAMEBUFFER | USAGE_CPU_READ_OFTEN | USAGE_CPU_WRITE_OFTEN,
            stride: 0,
            rfu0: 0,
            rfu1: 0,
        };

        let mut bufs = Vec::with_capacity(RING);
        let mut fds = Vec::with_capacity(RING);
        for _ in 0..RING {
            let mut raw: *mut c_void = core::ptr::null_mut();
            let rc = unsafe { (api.allocate)(&desc, &mut raw) };
            if rc != 0 || raw.is_null() {
                break;
            }
            let native = unsafe { (api.native_handle)(raw) };
            if native.is_null() {
                unsafe { (api.release)(raw) };
                break;
            }
            // native_handle_t: { int version; int numFds; int numInts; int data[]; }
            // 像素 fd 按 readlink 认，不能写死 data[0]：MTK 把 gralloc 元数据放 data[0]。
            let fd = unsafe { pixel_fd(native) };
            if fd < 0 {
                unsafe { (api.release)(raw) };
                break;
            }
            let dup = unsafe { dup_fd(fd) };
            if dup < 0 {
                unsafe { (api.release)(raw) };
                break;
            }
            bufs.push(raw);
            fds.push(dup);
        }

        if bufs.len() < 2 {
            for (b, f) in bufs.iter().zip(fds.iter()) {
                unsafe {
                    close_fd(*f);
                    (api.release)(*b);
                }
            }
            return None;
        }

        let name = CString::new("husk-wd").ok()?;
        let surface = unsafe { (api.sc_from_window)(window, name.as_ptr()) };
        if surface.is_null() {
            for (b, f) in bufs.iter().zip(fds.iter()) {
                unsafe {
                    close_fd(*f);
                    (api.release)(*b);
                }
            }
            return None;
        }
        let txn = unsafe { (api.txn_create)() };

        Some(Presenter { api, bufs, fds, surface, txn, desc })
    }

    pub fn count(&self) -> usize {
        self.bufs.len()
    }

    /// 每个缓冲的协议描述（线性、offset 0）。
    pub fn infos(&self) -> Vec<ffi::BufInfo> {
        let bpp = 4u32;
        (0..self.bufs.len())
            .map(|_| ffi::BufInfo::linear(self.desc.width * bpp, self.desc.width, self.desc.height, ffi::PIXEL_FORMAT_ABGR8888))
            .collect()
    }

    pub fn fds(&self) -> &[c_int] {
        &self.fds
    }

    /// 把第 `idx` 个缓冲提交给 SurfaceFlinger，`fence` 由 guest 的渲染 fence 转交。
    pub fn present(&self, idx: usize, fence: c_int) {
        if idx >= self.bufs.len() || self.txn.is_null() {
            return;
        }
        unsafe {
            (self.api.txn_set_buffer)(self.txn, self.surface, self.bufs[idx], fence);
            (self.api.txn_apply)(self.txn);
        }
    }

    /// 一个进程只该起一条呈现线程。
    pub fn claim_once() -> bool {
        !STARTED.swap(true, Ordering::SeqCst)
    }
}

impl Drop for Presenter {
    fn drop(&mut self) {
        unsafe {
            if !self.txn.is_null() {
                (self.api.txn_delete)(self.txn);
            }
            if !self.surface.is_null() {
                (self.api.sc_release)(self.surface);
            }
            for (b, f) in self.bufs.iter().zip(self.fds.iter()) {
                close_fd(*f);
                (self.api.release)(*b);
            }
        }
    }
}

extern "C" {
    fn dup(fd: c_int) -> c_int;
    fn close(fd: c_int) -> c_int;
}

unsafe fn dup_fd(fd: c_int) -> c_int {
    dup(fd)
}

unsafe fn close_fd(fd: c_int) {
    let _ = close(fd);
}
