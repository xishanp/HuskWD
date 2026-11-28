/* wd-egl-dmabuf-probe.c — Go/No-Go for the Wayland(WD) presentation chain.
 *
 * One process, no compositor, answers two questions the WD port depends on:
 *   1. can this guest create a *surfaceless* EGL display and render through zink?
 *   2. can it render into a dmabuf that the Vulkan driver allocated (Turnip/KGSL)?
 *
 * (2) is the exact contract the Anland consumer offers the compositor: the
 * buffer is allocated on the other side, the compositor only imports and draws.
 *
 * No dev headers exist in the guest rootfs, so every entry point is resolved
 * through dlopen/dlsym; EGL/GLES/Vulkan *types* come from headers at build time.
 * Build (macOS host, NDK clang, glibc sysroot, NDK headers for the types):
 *   clang --target=aarch64-linux-gnu --sysroot=/tmp/nr-toolchain/root \
 *         -I/tmp/wdinc -O2 -fuse-ld=lld -o wd-egl-dmabuf-probe wd-egl-dmabuf-probe.c
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <vulkan/vulkan.h>

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif
#ifndef DRM_FORMAT_ARGB8888
#define DRM_FORMAT_ARGB8888 0x34325241u /* 'AR24' — bytes B,G,R,A */
#endif

static int g_pass, g_fail;
static void ok(const char *m)   { g_pass++; printf("  PASS  %s\n", m); fflush(stdout); }
static void bad(const char *m)  { g_fail++; printf("  FAIL  %s\n", m); fflush(stdout); }
static void info(const char *m) { printf("  info  %s\n", m); fflush(stdout); }
static void *sym(void *h, const char *n) {
    void *p = dlsym(h, n);
    if (!p) { printf("  FAIL  missing symbol %s\n", n); g_fail++; }
    return p;
}

#define WD_W 256
#define WD_H 256

int main(void) {
    printf("wd-egl-dmabuf-probe: surfaceless EGL + dmabuf import\n");
    void *h_egl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    void *h_gl  = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
    void *h_vk  = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!h_egl || !h_gl || !h_vk) { bad("dlopen libEGL/libGLESv2/libvulkan"); goto out; }
    ok("dlopen libEGL.so.1 + libGLESv2.so.2 + libvulkan.so.1");

    /* ---------------- EGL ---------------- */
    PFNEGLGETPROCADDRESSPROC getProc = (PFNEGLGETPROCADDRESSPROC) sym(h_egl, "eglGetProcAddress");
    PFNEGLINITIALIZEPROC eglInit = (PFNEGLINITIALIZEPROC) sym(h_egl, "eglInitialize");
    PFNEGLQUERYSTRINGPROC eglQuery = (PFNEGLQUERYSTRINGPROC) sym(h_egl, "eglQueryString");
    PFNEGLGETERRORPROC eglError = (PFNEGLGETERRORPROC) sym(h_egl, "eglGetError");
    PFNEGLBINDAPIPROC eglBindAPI_ = (PFNEGLBINDAPIPROC) sym(h_egl, "eglBindAPI");
    PFNEGLCHOOSECONFIGPROC eglChoose = (PFNEGLCHOOSECONFIGPROC) sym(h_egl, "eglChooseConfig");
    PFNEGLCREATECONTEXTPROC eglCreateCtx = (PFNEGLCREATECONTEXTPROC) sym(h_egl, "eglCreateContext");
    PFNEGLMAKECURRENTPROC eglMakeCur = (PFNEGLMAKECURRENTPROC) sym(h_egl, "eglMakeCurrent");
    PFNEGLGETPLATFORMDISPLAYEXTPROC eglGetPlatformDisplay =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC) getProc("eglGetPlatformDisplayEXT");
    PFNEGLCREATEIMAGEKHRPROC eglCreateImage =
        (PFNEGLCREATEIMAGEKHRPROC) getProc("eglCreateImageKHR");
    if (!eglInit || !eglChoose || !eglGetPlatformDisplay || !eglCreateImage) {
        bad("EGL entry points (platform display / image) unavailable"); goto out;
    }

    const char *client_exts = eglQuery ? eglQuery(EGL_NO_DISPLAY, EGL_EXTENSIONS) : NULL;
    if (client_exts && strstr(client_exts, "EGL_MESA_platform_surfaceless"))
        ok("client advertises EGL_MESA_platform_surfaceless");
    else
        bad("client does not advertise EGL_MESA_platform_surfaceless");

    EGLDisplay dpy = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (dpy == EGL_NO_DISPLAY) { bad("eglGetPlatformDisplayEXT(SURFACELESS_MESA)"); goto out; }
    EGLint maj = 0, min = 0;
    if (!eglInit(dpy, &maj, &min)) { bad("eglInitialize on surfaceless display"); goto out; }
    { char b[96]; snprintf(b, sizeof b, "surfaceless EGL display initialised (%d.%d)", maj, min); ok(b); }
    info(eglQuery(dpy, EGL_VENDOR));

    const char *exts = eglQuery(dpy, EGL_EXTENSIONS);
    int has_import = exts && strstr(exts, "EGL_EXT_image_dma_buf_import");
    int has_mods   = exts && strstr(exts, "EGL_EXT_image_dma_buf_import_modifiers");
    has_import ? ok("EGL_EXT_image_dma_buf_import") : bad("EGL_EXT_image_dma_buf_import missing");
    has_mods ? ok("EGL_EXT_image_dma_buf_import_modifiers")
             : info("no EGL_EXT_image_dma_buf_import_modifiers: linear import only");

    /* ---------------- GL context, surfaceless ---------------- */
    const EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg = NULL; EGLint n = 0;
    if (!eglChoose(dpy, cfg_attr, &cfg, 1, &n) || n < 1) { bad("eglChooseConfig"); goto out; }
    eglBindAPI_(EGL_OPENGL_ES_API);
    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLContext ctx = eglCreateCtx(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (ctx == EGL_NO_CONTEXT) { bad("eglCreateContext"); goto out; }
    if (!eglMakeCur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        bad("eglMakeCurrent(EGL_NO_SURFACE)"); goto out;
    }
    ok("surfaceless GL context current");

    PFNGLGETSTRINGPROC glGetString_ = (PFNGLGETSTRINGPROC) sym(h_gl, "glGetString");
    PFNGLGENFRAMEBUFFERSPROC glGenFramebuffers_ = (PFNGLGENFRAMEBUFFERSPROC) sym(h_gl, "glGenFramebuffers");
    PFNGLBINDFRAMEBUFFERPROC glBindFramebuffer_ = (PFNGLBINDFRAMEBUFFERPROC) sym(h_gl, "glBindFramebuffer");
    PFNGLGENBUFFERSPROC glGenBuffers_ = (PFNGLGENBUFFERSPROC) NULL;
    PFNGLGENTEXTURESPROC glGenTextures_ = (PFNGLGENTEXTURESPROC) sym(h_gl, "glGenTextures");
    PFNGLBINDTEXTUREPROC glBindTexture_ = (PFNGLBINDTEXTUREPROC) sym(h_gl, "glBindTexture");
    PFNGLTEXIMAGE2DPROC glTexImage2D_ = (PFNGLTEXIMAGE2DPROC) sym(h_gl, "glTexImage2D");
    PFNGLTEXPARAMETERIPROC glTexParameteri_ = (PFNGLTEXPARAMETERIPROC) sym(h_gl, "glTexParameteri");
    PFNGLFRAMEBUFFERTEXTURE2DPROC glFramebufferTexture2D_ = (PFNGLFRAMEBUFFERTEXTURE2DPROC) sym(h_gl, "glFramebufferTexture2D");
    PFNGLCHECKFRAMEBUFFERSTATUSPROC glCheckFramebufferStatus_ = (PFNGLCHECKFRAMEBUFFERSTATUSPROC) sym(h_gl, "glCheckFramebufferStatus");
    PFNGLVIEWPORTPROC glViewport_ = (PFNGLVIEWPORTPROC) sym(h_gl, "glViewport");
    PFNGLCLEARCOLORPROC glClearColor_ = (PFNGLCLEARCOLORPROC) sym(h_gl, "glClearColor");
    PFNGLCLEARPROC glClear_ = (PFNGLCLEARPROC) sym(h_gl, "glClear");
    PFNGLREADPIXELSPROC glReadPixels_ = (PFNGLREADPIXELSPROC) sym(h_gl, "glReadPixels");
    PFNGLFINISHPROC glFinish_ = (PFNGLFINISHPROC) sym(h_gl, "glFinish");
    PFNGLGETERRORPROC glGetError_ = (PFNGLGETERRORPROC) sym(h_gl, "glGetError");
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC glImageTargetTexture2D =
        (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC) getProc("glEGLImageTargetTexture2DOES");
    (void) glGenBuffers_;

    printf("  info  GL_VERSION=%s\n  info  GL_RENDERER=%s\n",
           (const char *) glGetString_(GL_VERSION), (const char *) glGetString_(GL_RENDERER));

    GLuint fb = 0, tex = 0;
    glGenFramebuffers_(1, &fb);
    glBindFramebuffer_(GL_FRAMEBUFFER, fb);
    glGenTextures_(1, &tex);
    glBindTexture_(GL_TEXTURE_2D, tex);
    glTexImage2D_(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    if (glCheckFramebufferStatus_(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        bad("baseline FBO incomplete");
    } else {
        unsigned char px[4] = {0};
        glViewport_(0, 0, 64, 64);
        glClearColor_(0.2f, 0.6f, 0.9f, 1.0f);
        glClear_(GL_COLOR_BUFFER_BIT);
        glFinish_();
        glReadPixels_(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        char b[96];
        snprintf(b, sizeof b, "baseline render+readback = %02x%02x%02x%02x", px[0], px[1], px[2], px[3]);
        (px[0] > 20 && px[2] > 200) ? ok(b) : bad(b);
    }

    /* ---------------- Vulkan: allocate + export a dmabuf ---------------- */
    PFN_vkGetInstanceProcAddr vkGIPA = (PFN_vkGetInstanceProcAddr) sym(h_vk, "vkGetInstanceProcAddr");
    if (!vkGIPA) goto out;
    PFN_vkCreateInstance vkCreateInstance_ = (PFN_vkCreateInstance) vkGIPA(NULL, "vkCreateInstance");
    VkApplicationInfo ai = {0};
    ai.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    ai.pApplicationName = "wd-egl-dmabuf-probe";
    ai.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &ai;
    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance_(&ici, NULL, &inst) != VK_SUCCESS) { bad("vkCreateInstance"); goto out; }
    ok("vkCreateInstance (Turnip ICD)");

    PFN_vkEnumeratePhysicalDevices vkEnumDev =
        (PFN_vkEnumeratePhysicalDevices) vkGIPA(inst, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties vkGetProps =
        (PFN_vkGetPhysicalDeviceProperties) vkGIPA(inst, "vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetMemProps =
        (PFN_vkGetPhysicalDeviceMemoryProperties) vkGIPA(inst, "vkGetPhysicalDeviceMemoryProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetQfProps =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties) vkGIPA(inst, "vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkCreateDevice vkCreateDevice_ = (PFN_vkCreateDevice) vkGIPA(inst, "vkCreateDevice");

    VkPhysicalDevice pdev[8]; uint32_t npdev = 8;
    if (vkEnumDev(inst, &npdev, pdev) != VK_SUCCESS || npdev == 0) {
        bad("vkEnumeratePhysicalDevices -> 0 devices"); goto out;
    }
    VkPhysicalDeviceProperties props;
    vkGetProps(pdev[0], &props);
    { char b[160]; snprintf(b, sizeof b, "device: %s  vendor=0x%04x device=0x%04x api=%u.%u.%u",
        props.deviceName, props.vendorID, props.deviceID,
        VK_VERSION_MAJOR(props.apiVersion), VK_VERSION_MINOR(props.apiVersion), VK_VERSION_PATCH(props.apiVersion));
      ok(b); }

    uint32_t nqf = 0;
    vkGetQfProps(pdev[0], &nqf, NULL);
    if (nqf == 0) { bad("no Vulkan queue families"); goto out; }
    VkQueueFamilyProperties *qf = calloc(nqf, sizeof *qf);
    vkGetQfProps(pdev[0], &nqf, qf);
    uint32_t qfi = 0; int have_q = 0;
    for (uint32_t i = 0; i < nqf; i++)
        if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qfi = i; have_q = 1; break; }
    free(qf);
    if (!have_q) { qfi = 0; info("no graphics queue family; using family 0"); }

    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {0};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = qfi; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    const char *dev_exts[] = {
        VK_KHR_EXTERNAL_MEMORY_EXTENSION_NAME,
        VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME,
        VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME,
    };
    VkDeviceCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 3; dci.ppEnabledExtensionNames = dev_exts;
    VkDevice dev = VK_NULL_HANDLE;
    VkResult vr = vkCreateDevice_(pdev[0], &dci, NULL, &dev);
    if (vr != VK_SUCCESS) {
        char b[128];
        snprintf(b, sizeof b, "vkCreateDevice with external_memory_fd + dma_buf ext (VkResult=%d)", vr);
        bad(b); goto out;
    }
    ok("vkCreateDevice with VK_KHR_external_memory_fd + VK_EXT_external_memory_dma_buf");

    /* Device-level entry points must come from vkGetDeviceProcAddr: the
       validation layer rejects vkGetInstanceProcAddr(VkDevice) outright. */
    PFN_vkGetDeviceProcAddr vkGDPA = (PFN_vkGetDeviceProcAddr) vkGIPA(inst, "vkGetDeviceProcAddr");
    if (!vkGDPA) { bad("vkGetDeviceProcAddr unavailable"); goto out; }
    PFN_vkCreateBuffer vkCreateBuffer_ = (PFN_vkCreateBuffer) vkGDPA(dev, "vkCreateBuffer");
    PFN_vkGetBufferMemoryRequirements vkBufMemReq =
        (PFN_vkGetBufferMemoryRequirements) vkGDPA(dev, "vkGetBufferMemoryRequirements");
    PFN_vkAllocateMemory vkAlloc = (PFN_vkAllocateMemory) vkGDPA(dev, "vkAllocateMemory");
    PFN_vkBindBufferMemory vkBind = (PFN_vkBindBufferMemory) vkGDPA(dev, "vkBindBufferMemory");
    PFN_vkGetMemoryFdKHR vkGetFd = (PFN_vkGetMemoryFdKHR) vkGDPA(dev, "vkGetMemoryFdKHR");
    PFN_vkMapMemory vkMap = (PFN_vkMapMemory) vkGDPA(dev, "vkMapMemory");

    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = (VkDeviceSize) WD_W * WD_H * 4;
    bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buf = VK_NULL_HANDLE;
    if (vkCreateBuffer_(dev, &bci, NULL, &buf) != VK_SUCCESS) { bad("vkCreateBuffer"); goto out; }
    VkMemoryRequirements req;
    vkBufMemReq(dev, buf, &req);
    VkPhysicalDeviceMemoryProperties mp;
    vkGetMemProps(pdev[0], &mp);
    uint32_t mti = UINT32_MAX;
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
        if ((req.memoryTypeBits & (1u << i)) &&
            (mp.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) &&
            (mp.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) { mti = i; break; }
    }
    if (mti == UINT32_MAX) { bad("no host-visible coherent memory type"); goto out; }
    VkExportMemoryAllocateInfo exp = {0};
    exp.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO;
    exp.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.pNext = &exp;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = mti;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    vr = vkAlloc(dev, &mai, NULL, &mem);
    if (vr != VK_SUCCESS) {
        char b[128]; snprintf(b, sizeof b, "vkAllocateMemory(exportable dma-buf) VkResult=%d", vr);
        bad(b); goto out;
    }
    if (vkBind(dev, buf, mem, 0) != VK_SUCCESS) { bad("vkBindBufferMemory"); goto out; }
    ok("Vulkan buffer + exportable memory allocated on KGSL");

    VkMemoryGetFdInfoKHR gfd = {0};
    gfd.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR;
    gfd.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    gfd.memory = mem;
    int dmabuf = -1;
    vr = vkGetFd(dev, &gfd, &dmabuf);
    if (vr != VK_SUCCESS || dmabuf < 0) {
        char b[128]; snprintf(b, sizeof b, "vkGetMemoryFdKHR VkResult=%d fd=%d", vr, dmabuf);
        bad(b); goto out;
    }
    { char b[96]; snprintf(b, sizeof b, "vkGetMemoryFdKHR -> dma-buf fd %d", dmabuf); ok(b); }

    /* ---------------- EGL import + render into it ---------------- */
    EGLint img_attr[24]; int k = 0;
    img_attr[k++] = EGL_WIDTH;  img_attr[k++] = WD_W;
    img_attr[k++] = EGL_HEIGHT; img_attr[k++] = WD_H;
    img_attr[k++] = EGL_LINUX_DRM_FOURCC_EXT;      img_attr[k++] = (EGLint) DRM_FORMAT_ARGB8888;
    img_attr[k++] = EGL_DMA_BUF_PLANE0_FD_EXT;     img_attr[k++] = dmabuf;
    img_attr[k++] = EGL_DMA_BUF_PLANE0_OFFSET_EXT; img_attr[k++] = 0;
    img_attr[k++] = EGL_DMA_BUF_PLANE0_PITCH_EXT;  img_attr[k++] = WD_W * 4;
    img_attr[k++] = EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT; img_attr[k++] = 0; /* MOD_LINEAR */
    img_attr[k++] = EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT; img_attr[k++] = 0;
    img_attr[k++] = EGL_NONE;

    EGLImage img = eglCreateImage(dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, img_attr);
    if (img == EGL_NO_IMAGE) {
        char b[128]; snprintf(b, sizeof b, "eglCreateImageKHR(dma-buf) failed, EGL error 0x%04x", eglError());
        bad(b); goto out;
    }
    ok("eglCreateImageKHR imported the Vulkan dma-buf (linear)");

    glGenTextures_(1, &tex);
    glBindTexture_(GL_TEXTURE_2D, tex);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri_(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glImageTargetTexture2D(GL_TEXTURE_2D, img);
    glGenFramebuffers_(1, &fb);
    glBindFramebuffer_(GL_FRAMEBUFFER, fb);
    glFramebufferTexture2D_(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    GLenum st = glCheckFramebufferStatus_(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) {
        char b[96]; snprintf(b, sizeof b, "FBO on imported dma-buf incomplete: 0x%04x", st);
        bad(b); goto out;
    }
    ok("FBO complete on the imported dma-buf");

    glViewport_(0, 0, WD_W, WD_H);
    glClearColor_(0.4f, 0.2f, 0.9f, 1.0f);   /* R=102 G=51 B=229, stored B,G,R,A */
    glClear_(GL_COLOR_BUFFER_BIT);
    glFinish_();

    void *map = NULL;
    if (vkMap(dev, mem, 0, VK_WHOLE_SIZE, 0, &map) != VK_SUCCESS) { bad("vkMapMemory"); goto out; }
    {
        unsigned char *p = (unsigned char *) map;
        char b[128];
        snprintf(b, sizeof b, "readback via Vulkan mapping: B=%u G=%u R=%u A=%u", p[0], p[1], p[2], p[3]);
        (p[0] > 210 && p[1] >= 40 && p[1] <= 62 && p[2] > 80 && p[2] < 130) ? ok(b) : bad(b);
    }
    { GLenum glerr = glGetError_(); if (glerr) { char b[64]; snprintf(b, sizeof b, "GL error 0x%04x", glerr); bad(b); } }

out:
    printf("\nWD_EGL_PROBE PASS=%d FAIL=%d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
