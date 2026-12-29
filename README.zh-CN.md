# ffmpeg

基于 `dynload` 的跨平台 Lin FFmpeg 6/7/8 动态绑定库，提供可审计的 ABI 稳定 C Shim（`cshim/lin_ffmpeg_shim.{h,c}`）与用于无头 CI 的离线 `MockBackend`。

## 架构说明

FFmpeg 6（`avformat 60`）、7（`avformat 61`）与 8（`avformat 62`）在 `AVFormatContext`/`AVPacket`/`AVFrame`/`AVCodecContext` 内部字段偏移上存在跨主版本变化。为避免脆性硬编码偏移同时保持 Lin 侧零编译期 C 链接：

- **`cshim/lin_ffmpeg_shim.h` 与 `cshim/lin_ffmpeg_shim.c`**：精简可审计的 C Shim，封装 12 个扁平、带边界校验的 C 函数（`lin_ff_abi_version`、`lin_ff_open_input`、`lin_ff_close_input`、`lin_ff_stream_count`、`lin_ff_stream_info`、`lin_ff_read_packet`、`lin_ff_decoder_open`、`lin_ff_decoder_close`、`lin_ff_send_packet`、`lin_ff_receive_frame`、`lin_ff_frame_to_rgba`、`lin_ff_sws_scale_rgba`）。
- **动态加载（`FfmpegLib.LoadShim` / `FfmpegLib.LoadShimDefault`）**：优先读取 `LIN_FFMPEG_SHIM_LIB` 或标准共享库名（`liblin_ffmpeg_shim.dylib` / `.so` / `.dll`），校验 `lin_ff_abi_version() == 1`，并将 `MediaInput`、`VideoDecoder`、`AudioDecoder` 与 `SwsScaler` 直接分派至原生 FFmpeg。
- **Fail-closed 提示**：若未加载 `liblin_ffmpeg_shim`，依赖不透明结构体字段的调用将返回 `FfmpegErrorKind.ShimNotLoaded` 与明确构建指引。

## 构建 C Shim

```bash
make -C cshim
export LIN_FFMPEG_SHIM_LIB="$PWD/cshim/liblin_ffmpeg_shim.dylib" # Linux 下为 .so
```

## 许可证

Apache-2.0
