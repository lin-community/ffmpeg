/*
 * lin_ffmpeg_shim.h — ABI-stable flat C shim for FFmpeg 6/7/8 opaque structs.
 *
 * Isolates Lin `core.ffi`/`dynload` callers from FFmpeg major-version struct
 * layout shifts (`AVFormatContext`, `AVPacket`, `AVFrame`, `AVCodecContext`,
 * `SwsContext`) behind 12 flat, bounds-checked C functions.
 */
#ifndef LIN_FFMPEG_SHIM_H
#define LIN_FFMPEG_SHIM_H

#include <stdint.h>

#ifdef _WIN32
#define LIN_FF_API __declspec(dllexport)
#else
#define LIN_FF_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define LIN_FF_ABI_VERSION   1u
#define LIN_FF_OK            0
#define LIN_FF_EOF           1
#define LIN_FF_AGAIN         2
#define LIN_FF_ERR_EINVAL   (-22)
#define LIN_FF_ERR_SMALL_BUF (-34)
#define LIN_FF_ERR_NOMEM    (-12)

/* Returns LIN_FF_ABI_VERSION (1). */
LIN_FF_API uint32_t lin_ff_abi_version(void);

/* Container demuxing */
LIN_FF_API int32_t lin_ff_open_input(const char *path, void **out_ctx);
LIN_FF_API void lin_ff_close_input(void **ctx);
LIN_FF_API int32_t lin_ff_stream_count(void *ctx);
LIN_FF_API int32_t lin_ff_stream_info(
    void *ctx,
    int32_t stream_index,
    int32_t *out_media_type,
    int32_t *out_codec_id,
    int32_t *out_width,
    int32_t *out_height,
    int32_t *out_sample_rate,
    int32_t *out_channels,
    int32_t *out_tb_num,
    int32_t *out_tb_den,
    int64_t *out_duration);

/*
 * Reads next demuxed packet.
 * Returns LIN_FF_OK (0) on packet, LIN_FF_EOF (1) at EOF, LIN_FF_ERR_SMALL_BUF (-34)
 * when buf_cap < required length (writes required bytes into *out_len and keeps packet
 * buffered for retry), or negative error code on failure.
 */
LIN_FF_API int32_t lin_ff_read_packet(
    void *ctx,
    int32_t *out_stream_index,
    int64_t *out_pts,
    int64_t *out_dts,
    int32_t *out_keyframe,
    uint8_t *out_buf,
    int32_t buf_cap,
    int32_t *out_len);

/* Video / audio decoding */
LIN_FF_API int32_t lin_ff_decoder_open(int32_t codec_id, const char *hw_device, void **out_dec);
LIN_FF_API void lin_ff_decoder_close(void **dec);
LIN_FF_API int32_t lin_ff_send_packet(
    void *dec,
    const uint8_t *data,
    int32_t len,
    int64_t pts,
    int64_t dts);
LIN_FF_API int32_t lin_ff_receive_frame(
    void *dec,
    int32_t *out_width,
    int32_t *out_height,
    int32_t *out_pix_fmt,
    int32_t *out_sample_rate,
    int32_t *out_channels,
    int32_t *out_nb_samples,
    int64_t *out_pts,
    uint8_t *out_buf,
    int32_t buf_cap,
    int32_t *out_len);
LIN_FF_API int32_t lin_ff_frame_to_rgba(
    void *dec,
    uint8_t *out_rgba,
    int32_t out_cap,
    int32_t *out_width,
    int32_t *out_height,
    int32_t *out_len);

/* RGBA bilinear scaling via libswscale */
LIN_FF_API int32_t lin_ff_sws_scale_rgba(
    int32_t src_w,
    int32_t src_h,
    const uint8_t *src_rgba,
    int32_t dst_w,
    int32_t dst_h,
    uint8_t *dst_rgba,
    int32_t dst_cap);

#ifdef __cplusplus
}
#endif

#endif /* LIN_FFMPEG_SHIM_H */
