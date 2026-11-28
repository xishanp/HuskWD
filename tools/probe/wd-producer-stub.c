/* WD(Anland) 生产者冒烟桩：不接合成器，只验证「daemon + 消费者 + 上屏」这一段。
 *
 * 它做的事：连 daemon → 等消费者选中一个缓冲 → 直接把动画帧写进那个 dma-buf →
 * 报一次 render-done。画面出现且会动，就说明 fd 交接、缓冲环、SurfaceControl
 * 提交三段都通了；mutter 那一步是后面的事，不许拿这个冒充桌面可用。
 *
 * 用法: wd-producer-stub <socket-path> [seconds]
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>

#include "display_producer.h"

int main(int argc, char **argv)
{
    const char *sock = (argc > 1) ? argv[1] : "/run/husk/display.sock";
    int seconds = (argc > 2) ? atoi(argv[2]) : 20;
    display_ctx *ctx = NULL;
    uint32_t w = 0, h = 0, fmt = 0, refresh = 0;

    if (connect_to_deamon(&ctx, sock) < 0 || !ctx) {
        fprintf(stderr, "wd-producer-stub: connect %s failed\n", sock);
        return 1;
    }
    if (get_screen_info(ctx, &w, &h, &fmt, &refresh) < 0) {
        fprintf(stderr, "wd-producer-stub: no screen info\n");
        return 1;
    }
    fprintf(stderr, "wd-producer-stub: %ux%u fmt=%u refresh=%u bufs=%d\n",
            w, h, fmt, refresh, get_buf_count(ctx));

    struct timespec t0, now;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int frames = 0;

    for (;;) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec - t0.tv_sec >= seconds)
            break;
        if (poll_buffer_ready(ctx, 500) != 1)
            continue;

        int idx = get_selected_idx(ctx);
        int fd = get_dmabuf_fd_at(ctx, idx);
        struct buf_info info;
        if (fd < 0 || get_dmabuf_info_at(ctx, idx, &info) < 0)
            continue;

        size_t size = (size_t) info.stride * info.height;
        void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, info.offset);
        if (p == MAP_FAILED)
            continue;

        /* 线性 ABGR8888：跑一根竖条 + 每帧变化的底色，肉眼能看出是否在走帧。 */
        uint8_t *row = p;
        int band = (frames * 8) % (int) w;
        for (uint32_t y = 0; y < info.height; y++) {
            uint32_t *px = (uint32_t *) (row + (size_t) y * info.stride);
            for (uint32_t x = 0; x < info.width; x++) {
                int in_band = (x >= (uint32_t) band && x < (uint32_t) band + 48);
                uint8_t r = in_band ? 0xff : 0x20;
                uint8_t g = (uint8_t) (y * 255 / info.height);
                uint8_t b = in_band ? 0xff : 0x80;
                px[x] = (uint32_t) 0xff000000u | ((uint32_t) r << 16) | ((uint32_t) g << 8) | b;
            }
        }
        munmap(p, size);

        set_render_fence(ctx, -1);
        trigger_refresh(ctx);
        frames++;
    }

    fprintf(stderr, "wd-producer-stub: %d frames\n", frames);
    disconnect(ctx);
    return frames > 0 ? 0 : 2;
}
