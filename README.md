# ffmpeg

English | [简体中文](README.zh-CN.md)

Cross-platform dynamic FFmpeg 6/7/8 bindings for [Lin](https://github.com/linlang-dev/lin) (`>= 0.22.0`) via `dynload`, paired with an auditable, ABI-stable C shim (`cshim/lin_ffmpeg_shim.{h,c}`) and an offline `MockBackend` for deterministic headless CI.

> **Status:** `(ffi)` package (`lin.toml` omits `pure` intentionally). Real demux/decode/RGBA conversion/scaling runs through the 12-function C shim (`liblin_ffmpeg_shim`); headless tests and CI run offline against `MockBackend`.

## Requirements

- **Lin**: `>= 0.22.0`
- **Dependency**: `"lin-community/dynload" = ">=0.1.4"`
- **Runtime (optional for native media)**: FFmpeg 6/7/8 shared libraries plus the built C shim (`cshim/`)

## Installation

```toml
[dependencies]
"lin-community/ffmpeg" = "0.1.1"
```

## Architecture

FFmpeg 6 (`avformat 60`), 7 (`avformat 61`), and 8 (`avformat 62`) shift internal field offsets in `AVFormatContext`, `AVPacket`, `AVFrame`, and `AVCodecContext`. To eliminate brittle struct-offset guessing while keeping zero compile-time C linkage in Lin:

- **`cshim/lin_ffmpeg_shim.h` & `cshim/lin_ffmpeg_shim.c`**: Small, auditable C shim exposing 12 flat, bounds-checked functions (`lin_ff_abi_version`, `lin_ff_open_input`, `lin_ff_close_input`, `lin_ff_stream_count`, `lin_ff_stream_info`, `lin_ff_read_packet`, `lin_ff_decoder_open`, `lin_ff_decoder_close`, `lin_ff_send_packet`, `lin_ff_receive_frame`, `lin_ff_frame_to_rgba`, `lin_ff_sws_scale_rgba`).
- **Dynamic loading (`FfmpegLib.LoadShim` / `FfmpegLib.LoadShimDefault`)**: Resolves `LIN_FFMPEG_SHIM_LIB` or standard OS shared library names (`liblin_ffmpeg_shim.dylib` / `.so` / `.dll`), verifies `lin_ff_abi_version() == 1`, and dispatches `MediaInput`, `VideoDecoder`, `AudioDecoder`, and `SwsScaler` directly to native FFmpeg.
- **Fail-closed fallback**: If only raw FFmpeg libraries are loaded without `liblin_ffmpeg_shim`, struct-dependent calls return `FfmpegErrorKind.ShimNotLoaded` with an explicit build hint.

## Building the C Shim

```bash
make -C cshim
export LIN_FFMPEG_SHIM_LIB="$PWD/cshim/liblin_ffmpeg_shim.dylib" # or .so on Linux
```

## Quick Start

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

## Benchmarks

Recorded reference medians (`aarch64-macos`):

| Benchmark | Median |
| :--- | :---: |
| `VersionDecode` | `38.9 ns` |
| `MockDecoderRoundtrip` | `968.3 ns` |
| `MockSwsScaleCall` | `197.6 ns` |
| `CandidateResolve` | `8.0 us` |

## License

Apache-2.0
