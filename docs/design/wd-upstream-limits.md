# 上游快照的已知限制与复核结论

对象：`src/protocol/` 下 vendored 的 Anland 快照（pin `c1f3916`）。
背景：2026-11-30 一份外部静态审计提出四条"工程风险"，逐条回到源码复核，结论如下。

复核口径：只看 `src/protocol/` 与 `host/wd/` 的真实代码，不看二手描述。

## 1 recv_fds 只做一次 recvmsg —— 成立，但已有保护

`src/protocol/common/socket_utils.c` 的 `recv_fds()` 确实只调一次 `recvmsg()`，没有循环补读。

调用点 `display_daemon.c` 的 `handle_accept()` 紧接着有长度判定：

```c
int n = recv_fds(client_fd, &hdr, sizeof(hdr), fds, MAX_FDS, &fd_count);
if (n < (int)sizeof(struct ctrl_msg)) {
    close(client_fd);
    return;
}
```

也就是**短读会直接断开这条连接，不会按错位解析**。实际影响是极偶发的重连，不是协议错乱、
更不是内存越界。控制消息都是定长小包，UNIX 域流式 socket 在同机小包下几乎不会短读。

结论：真实但低危。真正的修法要动 vendored 快照，而这份快照有字节级门禁（`make check`
比 `SHA256SUMS`），改它等于放弃"同版本组件配套"这条防线。留作上游项，不在本仓库改。

## 2 未检查 MSG_CTRUNC —— 成立，影响面有限

`recv_fds()` 取 cmsg 时没判 `msg.msg_flags & MSG_CTRUNC`。控制缓冲按 `MAX_FDS` 开，
只有对端一次性塞超过 `MAX_FDS` 个 fd 才会截断，载荷更大时连接会被上面的长度判定挡掉。

结论：真实，同一处置——上游项。

## 3 fence 错误处理 —— 基本到位，缺一处级别校验

`libdisplay_consumer/display_consumer.c:refresh_done()`：

- `poll()` 5 秒超时，超时或非 POLLIN → `enter_fallback()`；渲染线程不会吊死。
- `recvmsg(MSG_DONTWAIT)`：`n == 0` 视为生产者关闭 → fallback；`n < 0` 时不覆盖 `rfence`，
  按"就绪"处理，正好绕开 poll 与 recvmsg 之间 fence_fd 被换掉的竞态。
- 只在 `cmsg_type == SCM_RIGHTS` 时拷 fd，没有 fd 时 `rfence` 保持 -1，无泄漏。

缺的一处：没判 `cmsg_level == SOL_SOCKET`。极端情况下会读到非 SOL_SOCKET 的 cmsg。
结论：真实但影响极小，上游项。

另需明确：当前是**同步回退**（等 fence 再上屏），不是完整异步同步。功能成立、帧率达标
（两条链 60.69 fps），异步化属性能增强，不是缺陷。

## 4 host/wd 的 fd 回退 —— 参考实现，应用侧另有代码

`host/wd/present.rs` 与 `host/wd/daemon.rs` 不参与任何构建（本仓库没有 Cargo.toml），
是宿主侧参考实现；`daemon.rs` 里只有 `extern` 声明，线程由调用方持有，不存在
"worker 没有 JoinHandle"的问题——`src/protocol/libdisplay_daemon/display_daemon.c`
里根本没有 `pthread_create`，`daemon_run()` 跑在调用线程上。

真正跑在设备上的是应用侧 `wd_bridge.c` 的 `pick_pixel_fd()`：先按 `/proc/self/fd/N`
的 readlink 认 `/dmabuf`，认不到才退 `data[1]`、再退 `data[0]`。高通只有 1 个 fd（`data[0]` 即像素），
天玑 3 个（`data[0]` 是 gralloc 元数据、`data[1]` 是像素）。回退不是保险丝而是这两家的
实际布局，收紧成"认不到就报错"会让高通起不来。

## 5 结论

四条里没有一条需要改 vendored 快照才能保证正确性；两条是上游健壮性改进，一条已具备保护，
一条是"参考实现被当成运行代码"的误读。

后续若要收口，按这个顺序：上游 recv 循环与 cmsg 校验 → fence 异步化 → 客户端 fd 严格校验。
三项都在 `ROADMAP.md` 的增强项里。
