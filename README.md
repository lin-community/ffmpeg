# ffmpeg

> [!WARNING]
> **Experimental (Symbol Probe + Offline Mock Backend Only)**: Native library calls for `StreamCount`, `ReadPacketBytes`, `SendPacket`, `ReceiveFrame`, `ScaleInto`, and `SwrResampler.New`/`ConvertInto` intentionally return `.UnsupportedAbi` because FFmpeg 6/7/8 C struct layouts (`AVFormatContext`, `AVPacket`, `AVFrame`, `AVChannelLayout`) vary across ABI versions. Only symbol loading/probing and the offline mock backend are active today.

Cross-platform dynamic FFI bindings for **FFmpeg 6 / 7 / 8** (`libavformat`, `libavcodec`, `libavutil`, `libswscale`, `libswresample`) for the [Lin](https://github.com/linlang-dev/lin) programming language, built on top of [`dynload`](https://github.com/lin-community/dynload).

- Zero compile-time `@Link` dependency on system FFmpeg libraries.
- Atomic all-or-nothing loading via `dynload.SafeRegistry` (replaced handles are retired for process lifetime rather than prematurely `dlclose`d).
- Strict FFmpeg 6 / 7 / 8 major-era ABI validation (unknown or mixed-era libraries fail with `.UnsupportedAbi`).
- Idempotent `Close()` across `MediaInput`, `MediaOutput`, `VideoDecoder`, `AudioDecoder`, `SwsScaler`, and `SwrResampler`.
- Offline in-memory mock backend (`FfmpegLib.FromMockForTest()`) so headless CI runs cleanly without FFmpeg installed.

## Requirements

- Lin `>= 0.21.3`
- Dependency: `lin-community/dynload >= 0.1.4`
- Optional runtime FFmpeg shared libraries (FFmpeg 6.x / 7.x / 8.x). Override search paths with `LIN_FFMPEG_DIR` or `FFMPEG_LIB_PATH`.

## Quick Start

```lin
import ffmpeg

let lib = ffmpeg.FfmpegLib.FromMockForTest() // or ffmpeg.FfmpegLib.LoadDefault()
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

## Public API Overview

- Errors & ABI: `FfmpegErrorKind`, `FfmpegError`, `FfmpegVersions`, `ValidateFfmpegVersions`, `ResolveAllCandidates`
- Loader: `FfmpegLib` (`LoadDefault`, `LoadFromDir`, `IsLoaded`, `Versions`, `RetiredCount`, `ProbeHwDecoders`, `FromMockForTest`)
- Containers: `MediaInput`, `MediaOutput`
- Codecs & Frames: `FfmpegFrame`, `VideoDecoder`, `AudioDecoder`
- Conversion: `SwsScaler`, `SwrResampler`

## Known Limitations

- **License disclaimer**: Depending on how it is built, FFmpeg itself is licensed under **LGPL v2.1+** or **GPL v2+/v3+**. This package is an Apache-2.0 dynamic loading wrapper only and **does not bundle or redistribute any FFmpeg binaries**. Downstream applications remain responsible for complying with the license obligations of the host FFmpeg build they load at runtime.
- **ABI scope**: Only FFmpeg 6 / 7 / 8 major eras (`avformat` 60/61/62, `avcodec` 60/61/62, `avutil` 58/59/60, `swscale` 7/8/9, `swresample` 4/5/6) are accepted; mixed-era or older/newer versions return `.UnsupportedAbi`.
- **Native struct shims**: To avoid unsafe guesswork on evolving C struct offsets (`AVFormatContext`, `AVPacket`, `AVFrame`, `AVChannelLayout`), native-library calls for `StreamCount`, `ReadPacketBytes`, `SendPacket`, `ReceiveFrame`, `ScaleInto`, and `SwrResampler.New/ConvertInto` fail safely with `.UnsupportedAbi` until ABI-verified C getter/setter shims are linked. The mock backend exercises the complete API and lifecycle state machines in CI.
- **Retired handles**: Following `dynload.SafeRegistry` semantics, replaced dynamic library handles are kept mapped for the lifetime of the process to prevent dangling function pointers.

## Performance Baselines

Measured with `lin bench . --samples 5 --time 200ms` (warmup `50ms`, `Lin 0.21.3`, `aarch64-macos`, offline mock backend):

| Benchmark | Median | Allocs/op | Notes |
| :--- | :---: | :---: | :--- |
| `BenchFfmpegVersionDecode` | 65.0 ns (+/-4.4%) | 0 B / 0 | FFmpeg 6/7/8 `ValidateFfmpegVersions` |
| `BenchFfmpegMockDecoderRoundtrip` | 4.3 us (+/-3.6%) | 128 B / 4 | Mock `VideoDecoder` send/receive |
| `BenchFfmpegMockSwsScaleCall` | 707.3 ns (+/-9.6%) | 0 B / 0 | Mock `SwsScaler.ScaleInto` dispatch |
| `BenchFfmpegCandidateResolve` | 30.8 us (+/-14.5%) | 2.6 KB / 35 | Cross-platform 5-library candidate resolution |

## License

Apache-2.0
