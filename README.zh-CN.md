# ffmpeg

> [!WARNING]
> **Experimental (Symbol Probe + Offline Mock Backend Only) / 实验性（仅符号探测 + 离线 Mock 后端）**：因 FFmpeg 6/7/8 各主版本的 C 结构体内存布局（`AVFormatContext`、`AVPacket`、`AVFrame`、`AVChannelLayout`）存在 ABI 差异，真库模式下的 `StreamCount`、`ReadPacketBytes`、`SendPacket`、`ReceiveFrame`、`ScaleInto` 与 `SwrResampler.New`/`ConvertInto` 当前有意统一返回 `.UnsupportedAbi`；目前仅提供动态库符号探测与离线 Mock 后端。

面向 [Lin](https://github.com/linlang-dev/lin) 语言的跨平台 **FFmpeg 6 / 7 / 8**（`libavformat`、`libavcodec`、`libavutil`、`libswscale`、`libswresample`）动态 FFI 绑定库，基于 [`dynload`](https://github.com/lin-community/dynload) 构建。

- 编译期零 `@Link` 静态链接依赖。
- 通过 `dynload.SafeRegistry` 原子加载全部 5 个动态库；失败时仅释放本次新建句柄，热重载替换的旧句柄保留至进程退出，避免悬垂函数指针。
- 严格校验 FFmpeg 6 / 7 / 8 主版本 ABI（未知或混用主版本返回 `.UnsupportedAbi`）。
- `MediaInput`、`MediaOutput`、`VideoDecoder`、`AudioDecoder`、`SwsScaler`、`SwrResampler` 均提供幂等 `Close()` 与释放后拦截（`.Closed`）。
- 内置离线内存 Mock 后端（`FfmpegLib.FromMockForTest()`），支持无 FFmpeg 环境的无头 CI 全绿运行。

## 环境要求

- Lin `>= 0.21.3`
- 依赖：`lin-community/dynload >= 0.1.4`
- 运行时可选系统 FFmpeg 动态库（FFmpeg 6.x / 7.x / 8.x），可通过环境变量 `LIN_FFMPEG_DIR` 或 `FFMPEG_LIB_PATH` 指定查找目录。

## 快速开始

```lin
import ffmpeg

let lib = ffmpeg.FfmpegLib.FromMockForTest() // 或 ffmpeg.FfmpegLib.LoadDefault()
let versions = try lib.Versions()
let hwDevices = try lib.ProbeHwDecoders()

var dec = try ffmpeg.VideoDecoder.OpenById(lib, 27, "")
defer {
	dec.Close()
}
let packet: List[U8] = [0x00u8, 0x00u8, 0x00u8, 0x01u8]
try dec.SendPacket(packet.AsSlice(), 0, 0)
if let .Some(frame) = try dec.ReceiveFrame() {
	println("decoded frame pts=" + frame.pts.ToString())
}
```

## 公开 API 概览

- 错误与 ABI：`FfmpegErrorKind`、`FfmpegError`、`FfmpegVersions`、`ValidateFfmpegVersions`、`ResolveAllCandidates`
- 加载器：`FfmpegLib`（`LoadDefault`、`LoadFromDir`、`IsLoaded`、`Versions`、`RetiredCount`、`ProbeHwDecoders`、`FromMockForTest`）
- 容器：`MediaInput`、`MediaOutput`
- 编解码与帧：`FfmpegFrame`、`VideoDecoder`、`AudioDecoder`
- 转换：`SwsScaler`、`SwrResampler`

## 已知限制（Known Limitations）

- **许可证免责声明**：FFmpeg 本体依编译选项可能为 **LGPL v2.1+** 或 **GPL v2+/v3+**；本包仅提供 Apache-2.0 动态加载胶水层，**不包含也不再分发任何 FFmpeg 二进制或动态库**。最终应用发行方须自行遵守宿主系统 FFmpeg 构建的开源许可证义务。
- **ABI 兼容范围**：仅接受 FFmpeg 6 / 7 / 8 一致主版本（`avformat` 60/61/62、`avcodec` 60/61/62、`avutil` 58/59/60、`swscale` 7/8/9、`swresample` 4/5/6），混用版本或过旧/过新版本均返回 `.UnsupportedAbi`。
- **原生结构体垫片限制**：为避免在缺少对应 C 头文件时盲猜 `AVFormatContext`、`AVPacket`、`AVFrame`、`AVChannelLayout` 的字段偏移，真库模式下 `StreamCount`、`ReadPacketBytes`、`SendPacket`、`ReceiveFrame`、`ScaleInto` 及 `SwrResampler.New/ConvertInto` 在接入经 ABI 验证的 C 垫片前会安全返回 `.UnsupportedAbi`；无头 CI 通过 Mock 后端完整验证 API 契约与生命周期。
- **句柄退休策略**：遵循 `dynload.SafeRegistry` 语义，被热替换的旧动态库句柄不会立即 `dlclose`，进程生命周期内保留映射以避免并发调用崩溃。

## 性能基线（Performance Baselines）

实测环境：`lin bench . --samples 5 --time 200ms`（warmup `50ms`，`Lin 0.21.3`，`aarch64-macos`，离线 Mock 后端）：

| 基准函数 | Median | Allocs/op | 说明 |
| :--- | :---: | :---: | :--- |
| `BenchFfmpegVersionDecode` | 65.0 ns (+/-4.4%) | 0 B / 0 | FFmpeg 6/7/8 `ValidateFfmpegVersions` |
| `BenchFfmpegMockDecoderRoundtrip` | 4.3 us (+/-3.6%) | 128 B / 4 | Mock `VideoDecoder` 收发帧 |
| `BenchFfmpegMockSwsScaleCall` | 707.3 ns (+/-9.6%) | 0 B / 0 | Mock `SwsScaler.ScaleInto` 分发 |
| `BenchFfmpegCandidateResolve` | 30.8 us (+/-14.5%) | 2.6 KB / 35 | 跨平台 5 库候选路径解析 |

## 许可证

Apache-2.0
