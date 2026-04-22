# nRF52840 ECG BLE 项目专业代码审查

> 审查日期: 2026-04-14
> 审查范围: 全部 27 个源文件 (~3500 行)
> 平台: nRF52840, NCS/Zephyr
> 审查人: Claude (嵌入式资深工程师审查)

## 工程概况

| 项目 | 内容 |
|------|------|
| 平台 | nRF52840, NCS/Zephyr |
| 功能 | BLE 心电采集 → 实时传输 / Flash 存储 |
| 代码量 | ~3500 行 (27 文件) |
| 架构 | App → Service → HAL (header) → Driver (Zephyr impl) |

---

## 一、CRITICAL — 必须修复的缺陷

### C1. 存储写入写入的是 fifo_reserved 指针，不是 ECG 数据

`svc_storage.c:286` — `svc_storage_write_packet(const void *pkt)`:

```c
int written = hal_storage_file_write(current_fd, pkt, ECG_PACKET_SIZE);
```

`pkt` 是 `ecg_pkt_t*`，结构体首成员是 `fifo_reserved` (指针, 4字节 on ARM)。
写入 Flash 的前 4 字节是这个指针值（栈地址），不是 ECG 数据。

**影响**: 录制模式下所有文件数据前 4 字节损坏，回放时完全不可用。

**修复方案**:
```c
int written = hal_storage_file_write(current_fd,
                    ((const ecg_pkt_t *)pkt)->data,
                    ((const ecg_pkt_t *)pkt)->data_len);
```

---

### C2. 文件头 total_samples 偏移量错误 (10 应为 11)

`svc_storage.c:259` — stop_recording 中 seek 偏移为 10，但实际应为 11：

```
文件头布局 (__packed):
  offset 0-1:   magic (uint16_t)          = 2 bytes
  offset 2-3:   version (uint16_t)        = 2 bytes
  offset 4:     sample_rate (uint8_t)     = 1 byte
  offset 5-10:  time_bcd[6]               = 6 bytes
  offset 11-14: total_samples (uint32_t)  = 4 bytes  <-- 实际位置
  offset 15-16: reserved (uint16_t)       = 2 bytes
```

代码写的是 `hal_storage_file_seek(current_fd, 10)`，少偏了 1 字节。
会覆盖 `time_bcd[5]` 的最后一字节，且 `total_samples` 低字节写入错误位置。

**修复方案**: `hal_storage_file_seek(current_fd, 10)` → `hal_storage_file_seek(current_fd, 11)`

---

### C3. STORAGE_HEADER_SIZE 与实际结构体大小不匹配

```c
#define STORAGE_HEADER_SIZE      16    // 代码定义
// 实际 __packed 结构体: 2+2+1+6+4+2 = 17 bytes
```

如果有代码依赖 `STORAGE_HEADER_SIZE` 做偏移计算，会导致差 1 字节的越界。

**修复方案**: 将 `STORAGE_HEADER_SIZE` 改为 17，或调整结构体使总大小恰好 16。

---

### C4. 数据包内存池无线程安全保护

`svc_ecg_acq.c:72-92` — `pkt_alloc()` 和 `pkt_free()` 操作 `pkt_used[]` 数组没有加锁：

- **`pkt_alloc()`** 由采集线程（优先级 -5）调用
- **`pkt_free()`** 由 BLE TX 线程（优先级 -2）调用

两个不同优先级的线程并发读写 `pkt_used[]` 数组。`pkt_alloc()` 的 check-then-set
两步操作之间如果被同优先级线程打断则可能 double-alloc。当前场景下采集线程优先级更高，
不会被打断，但这是脆弱的设计。

**修复方案**: 使用 `k_mem_slab` 或加 `irq_lock()` 保护。

---

### C5. svc_ecg_acq_stop() 存在竞态条件

`svc_ecg_acq.c:280-298`:

```c
drv_afe_stop_convert();                 // 1. 停硬件
k_poll_signal_raise(&stop_signal, 1);   // 2. 发信号
k_thread_suspend(acq_tid);              // 3. 立即挂起线程
```

`k_thread_suspend()` **不等**线程处理完 stop 信号。它会立即冻结线程，
不管线程当前在哪一行执行。如果采集线程正在 SPI 传输中途（CS 已拉低），
线程会被冻结在 `hal_spi_transfer()` 内部，CS 保持拉低状态直到下次 resume。

**修复方案**: 让线程自己 suspend，用 semaphore 确认完成：

```c
// 在 acq_thread 中:
if (stop_signal) {
    k_poll_signal_reset(&stop_signal);
    acq_running = false;
    k_sem_give(&stop_ack_sem);   // 通知 stop 完成
    k_thread_suspend(k_current_thread());  // 自己挂起
    continue;
}

// 在 svc_ecg_acq_stop 中:
k_poll_signal_raise(&stop_signal, 1);
k_sem_take(&stop_ack_sem, K_MSEC(100));  // 等线程确认
```

---

## 二、HIGH — 高风险问题

### H1. 日志模式 IMMEDIATE + RTT BLOCK 可能导致实时性破坏

`prj.conf`:
```
CONFIG_LOG_MODE_IMMEDIATE=y
CONFIG_LOG_BACKEND_RTT=y
CONFIG_LOG_BACKEND_RTT_MODE_BLOCK=y
```

IMMEDIATE 模式下 `LOG_xxx` 在调用线程中同步执行 RTT 写入。
`BLOCK` 模式下如果 RTT buffer 满，**当前线程会阻塞等待**。

风险点:
- 采集线程（优先级 -5）中 `LOG_WRN("SPI read failed")` 会阻塞
- BLE RX 回调（BT RX workqueue）中的 `LOG_HEXDUMP_INF` 会阻塞
- 如果 J-Link 未连接或 RTT buffer 滞后，会导致采样丢点或 BLE 回调超时

**修复方案**:
```
# 生产固件:
CONFIG_LOG_MODE_DEFERRED=y

# 或调试时保持 IMMEDIATE 但改为 DROP:
CONFIG_LOG_BACKEND_RTT_MODE_DROP=y
```

---

### H2. ECG 数据和命令响应共用同一 GATT Characteristic

`drv_ble_zephyr.c:503-508` — `hal_ble_send_response`:

```c
/* 复用 ECG Data 特征值发送响应 */
bt_conn_ref(conn);
int err = bt_gatt_notify(conn, &ecg_gatt_service.attrs[ECG_DATA_ATTR_IDX], data, len);
```

文件列表、存储状态等响应和 ECG 采样数据走同一个 Characteristic。
手机端无法区分数据包类型。如果 LIST_FILES 命令在采样期间执行，
响应包和 ECG 数据包会交错。

**修复方案**: 增加独立的 Response Characteristic，或在协议中定义 packet type byte。

---

### H3. 采集线程栈空间偏小

```c
#define ECG_ACQ_THREAD_STACKSIZE 1024
```

调用链: `ecg_acq_thread → drv_afe_read_sample → hal_spi_transfer → spi_transceive`

Zephyr `spi_transceive` 内部栈消耗约 200-300B。
`LOG_MODE_IMMEDIATE` 下日志函数在调用线程内同步执行，再消耗 ~200B。
加上 `k_poll` 和局部变量，剩余余量约 200-400B。

**修复方案**: 提升到 1536，或实测 `k_thread_stack_space_get()` 确认。

---

### H4. 架构层间耦合违规

| 位置 | 违规 | 说明 |
|------|------|------|
| `app_main.c:25` | App 层 include `driver/drv_board.h` | 应用层直接调驱动层 `drv_board_init()` |
| `svc_ecg_acq.c:24-25` | Service 层 include `driver/drv_board.h` + `driver/drv_lh00191.h` | 服务层直接调 `drv_afe_read_sample()` 等 |
| `svc_ecg_ble.c:55` | `svc_ecg_acq_get_fifo()` | BLE 服务直接依赖采集服务的内部 fifo |

最大的问题是 `svc_ecg_acq.c` 直接调用 `drv_afe_*` 函数。
如果将来 LH001-91 换成其他 AFE 芯片，需要改 Service 层代码，
违背了架构分层初衷。

**修复方案**: 将 `drv_afe_*` 接口抽象到 `hal_ecg_afe.h`，Service 层只调 HAL。

---

### H5. 无 BLE 发送流控

BLE TX 线程发送失败后直接丢弃数据包:

```c
hal_status_t ret = hal_ble_send_ecg_data(pkt->data, pkt->data_len);
if (ret != HAL_OK) {
    LOG_WRN("BLE send failed: %d", ret);
    // 丢弃，不重试
}
```

250Hz × 3 bytes/sample × 20 samples/packet = 每 80ms 一包。
如果 BLE 连接间隔波动，可能连续丢包。

**修复方案**: 至少加一个 drop counter 供 app 层查询，或实现简单重发。

---

## 三、MEDIUM — 设计与健壮性问题

### M1. Storage Driver 只支持单文件

`drv_storage_zephyr.c` 始终使用 `lfs_file_desc[0]`，`fd` 参数完全被忽略。
`hal_storage_file_open` 成功返回 0。当前只有一个录制文件场景下无问题，
但将来边录制边读会冲突。

### M2. file_list_cache 消耗 8KB RAM

```c
static char file_list_cache[STORAGE_MAX_FILES][STORAGE_MAX_PATH];  // 128 × 64 = 8192 bytes
```

nRF52840 有 256KB RAM，8KB 静态缓存占比 3%。且无并发保护。

### M3. BCD 时间解码无校验

`app_ecg_monitor.c:158-163` — SET_TIME 命令直接解码 BCD，不检查合法性:

```c
uint16_t year = 2000 + ((data[0] >> 4) * 10 + (data[0] & 0x0F));
```

收到非 BCD 值（如 0x2A）会算出错误年份而不是报错。

### M4. conn_param_update 延迟偏短

```c
k_work_reschedule(&param_update_work, K_MSEC(50));
```

iOS 建议至少 500ms 后发起参数更新。50ms 不会崩溃但可能导致 iOS 连接不稳定。

### c

多处注释写 "SPI1" 但实际使用 SPI3:
- `drv_board.c:13`: `SPI1 总线初始化 (LH001-91)` → 实际是 SPI3
- `drv_board.c:83`: `初始化 SPI1 总线` → 实际是 SPI3
- `drv_board.h:13`: `LH001-91 SPI 数据线 (SPI1)` → 实际是 SPI3
- `drv_board.c:15`: `I2C0 自检` → 实际是 I2C1

### M6. drv_gpio_zephyr.c 中断回调 pin 号传递的是物理 pin

```c
int pin = 0;
while (!(pins & BIT(pin))) { pin++; }
user_isr[i]((uint8_t)pin, user_data[i]);
```

`pins` 是 port-local pin bitmask，传给上层的是物理 pin 号，不是逻辑 pin 号。
目前两者刚好相同（PIN_DRDY=0=P1.00），但这是隐含假设。

### M7. 没有看门狗 (Watchdog) 配置

医疗设备固件应有 WDT 保护。如果采集线程或 BLE 线程死锁，没有恢复手段。

---

## 四、LOW — 代码质量与建议

### L1. extern 前向声明应移入头文件

`drv_board.c:38`:
```c
extern int drv_gpio_check_ready(void);
```
应放到 `drv_board.h` 或独立的 `drv_gpio.h` 中。

### L2. 缺少编译时静态断言

建议对关键结构体大小加 `_Static_assert`:
```c
_Static_assert(sizeof(storage_file_header_t) == 17, "header size mismatch");
_Static_assert(ECG_PACKET_SIZE == 62, "packet size mismatch");
```

### L3. hal_i2c_device_ready 零字节写入可能不被所有驱动支持

```c
int err = i2c_write(i2c_dev, NULL, 0, addr);
```
nRF TWIM 驱动对 0-length write 行为实现相关。更稳妥的做法是发 1 字节。

### L4. LIS2DH12 测试代码留在 drv_board.c 中

`i2c_lis2dh12_test()` 是 LIS2DH12 特定逻辑，不应在通用板级初始化中。
将来换成电源管理芯片后需删除。建议抽到独立驱动或加编译开关。

### L5. W25Q32 缺少 has-dpd / t-exit-dpd 配置

SPI NOR 驱动在 probe 时会发送 exit-deep-powerdown 命令。
如果不匹配可能影响启动时间。当前可用但非最优。

---

## 五、审查总结

| 严重度 | 数量 | 关键项 |
|--------|------|--------|
| **CRITICAL** | 5 | 存储数据损坏(C1)、偏移错误(C2)、头大小不匹配(C3)、内存池竞态(C4)、线程挂起竞态(C5) |
| **HIGH**     | 5 | 日志阻塞实时性(H1)、协议复用(H2)、栈溢出风险(H3)、架构违规(H4)、无流控(H5) |
| **MEDIUM**   | 7 | 单文件限制(M1)、缓存开销(M2)、输入校验(M3)、注释过时(M5)等 |
| **LOW**      | 5 | 代码规范与防御性编程 |

### 最优先修复顺序

1. **C1** — 存储数据写入错误（影响所有录制文件）
2. **C2** — 文件头偏移量 10→11
3. **C3** — STORAGE_HEADER_SIZE 16→17
4. **C5** — 采集停止的线程竞态
5. **C4** — 内存池加锁
6. **H1** — 日志模式改为 DROP 或 DEFERRED
7. **H3** — 采集线程栈提升到 1536
8. **H4** — 抽象 hal_ecg_afe.h，解除 Service→Driver 耦合
