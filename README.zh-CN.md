# ffmpeg

[English](README.md) | 简体中文

基于 `dynload` 的跨平台 [Lin](https://github.com/linlang-dev/lin)（`>= 0.22.0`）FFmpeg 6/7/8 动态绑定库，提供可审计的 ABI 稳定 C Shim（`cshim/lin_ffmpeg_shim.{h,c}`）与用于无头 CI 的离线 `MockBackend`。

> **状态说明：** 本包为 `(ffi)` 绑定包（`lin.toml` 有意省略 `pure` 字段）。真实解复用、解码、RGBA 转换与缩放经由 12 函数 C Shim（`liblin_ffmpeg_shim`）执行；无头测试与 CI 可通过离线 `MockBackend` 确定性运行。

## 环境要求

- **Lin**：`>= 0.22.0`
- **依赖**：`"lin-community/dynload" = ">=0.1.4"`
- **运行时（原生媒体处理可选）**：FFmpeg 6/7/8 共享库与构建好的 C Shim（`cshim/`）

## 安装

```toml
[dependencies]
"lin-community/ffmpeg" = "0.1.1"
```

## 架构说明

FFmpeg 6（`avformat 60`）、7（`avformat 61`）与 8（`avformat 62`）在 `AVFormatContext`、`AVPacket`、`AVFrame` 与 `AVCodecContext` 内部字段偏移上存在跨主版本变化。为避免脆性硬编码偏移同时保持 Lin 侧零编译期 C 链接：

- **`cshim/lin_ffmpeg_shim.h` 与 `cshim/lin_ffmpeg_shim.c`**：精简可审计的 C Shim，封装 12 个扁平、带边界校验的 C 函数（`lin_ff_abi_version`、`lin_ff_open_input`、`lin_ff_close_input`、`lin_ff_stream_count`、`lin_ff_stream_info`、`lin_ff_read_packet`、`lin_ff_decoder_open`、`lin_ff_decoder_close`、`lin_ff_send_packet`、`lin_ff_receive_frame`、`lin_ff_frame_to_rgba`、`lin_ff_sws_scale_rgba`）。
- **动态加载（`FfmpegLib.LoadShim` / `FfmpegLib.LoadShimDefault`）**：优先读取 `LIN_FFMPEG_SHIM_LIB` 或标准共享库名（`liblin_ffmpeg_shim.dylib` / `.so` / `.dll`），校验 `lin_ff_abi_version() == 1`，并将 `MediaInput`、`VideoDecoder`、`AudioDecoder` 与 `SwsScaler` 直接分派至原生 FFmpeg。
- **Fail-closed 提示**：若仅加载了原始 FFmpeg 库而未加载 `liblin_ffmpeg_shim`，依赖不透明结构体字段的调用将返回 `FfmpegErrorKind.ShimNotLoaded` 与明确构建指引。

## 构建 C Shim

```bash
make -C cshim
export LIN_FFMPEG_SHIM_LIB="$PWD/cshim/liblin_ffmpeg_shim.dylib" # Linux 下为 .so
```

## 快速开始

```lin
import ffmpeg

fun ProbeAndDecode(path: String) -> Unit ! ffmpeg.FfmpegError {
	let lib = try ffmpeg.FfmpegLib.LoadShimDefault()
	var inp = try ffmpeg.MediaInput.Open(lib, path)
	defer { inp.Close() }

	let info = try inp.StreamInfo(0)
	var dec = try ffmpeg.VideoDecoder.OpenById(lib, info.codecId, "")
	defer { dec.Close() }

	if let .Some(pkt) = try inp.ReadPacketBytes() {
		try dec.SendPacket(pkt.3.AsSlice(), pkt.1, pkt.1)
		if let .Some(frame) = try dec.ReceiveFrame() {
			_ = frame
		}
	}
	.Ok(.())
}
```

## 性能基准

参考中位数（`aarch64-macos`）：

| 基准项 | 中位数 |
| :--- | :---: |
| `VersionDecode` | `38.9 ns` |
| `MockDecoderRoundtrip` | `968.3 ns` |
| `MockSwsScaleCall` | `197.6 ns` |
| `CandidateResolve` | `8.0 us` |

## 许可证

Apache-2.0
