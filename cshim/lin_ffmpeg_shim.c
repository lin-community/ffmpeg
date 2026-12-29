/*
 * lin_ffmpeg_shim.c — Production FFmpeg 6/7/8 C ABI shim implementation.
 *
 * Build via `make -C cshim` (requires pkg-config + libavformat/libavcodec/libavutil/libswscale).
 */
#include "lin_ffmpeg_shim.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct LinFfInput {
    AVFormatContext *fmt;
    AVPacket *pkt;
    int has_buffered_pkt;
} LinFfInput;

typedef struct LinFfDecoder {
    AVCodecContext *ctx;
    AVPacket *pkt;
    AVFrame *frame;
    int has_frame;
} LinFfDecoder;

uint32_t lin_ff_abi_version(void) {
    return LIN_FF_ABI_VERSION;
}

int32_t lin_ff_open_input(const char *path, void **out_ctx) {
    if (!path || path[0] == '\0' || !out_ctx) {
        return LIN_FF_ERR_EINVAL;
    }
    *out_ctx = NULL;
    LinFfInput *in = (LinFfInput *)calloc(1, sizeof(LinFfInput));
    if (!in) {
        return LIN_FF_ERR_NOMEM;
    }
    int rc = avformat_open_input(&in->fmt, path, NULL, NULL);
    if (rc < 0) {
        free(in);
        return rc;
    }
    rc = avformat_find_stream_info(in->fmt, NULL);
    if (rc < 0) {
        avformat_close_input(&in->fmt);
        free(in);
        return rc;
    }
    in->pkt = av_packet_alloc();
    if (!in->pkt) {
        avformat_close_input(&in->fmt);
        free(in);
        return LIN_FF_ERR_NOMEM;
    }
    *out_ctx = (void *)in;
    return LIN_FF_OK;
}

void lin_ff_close_input(void **ctx) {
    if (!ctx || !*ctx) {
        return;
    }
    LinFfInput *in = (LinFfInput *)(*ctx);
    *ctx = NULL;
    if (in->pkt) {
        av_packet_free(&in->pkt);
    }
    if (in->fmt) {
        avformat_close_input(&in->fmt);
    }
    free(in);
}

int32_t lin_ff_stream_count(void *ctx) {
    if (!ctx) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfInput *in = (LinFfInput *)ctx;
    if (!in->fmt || in->fmt->nb_streams > (unsigned int)INT32_MAX) {
        return LIN_FF_ERR_EINVAL;
    }
    return (int32_t)in->fmt->nb_streams;
}

int32_t lin_ff_stream_info(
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
    int64_t *out_duration) {
    if (!ctx || stream_index < 0) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfInput *in = (LinFfInput *)ctx;
    if (!in->fmt || (unsigned int)stream_index >= in->fmt->nb_streams) {
        return LIN_FF_ERR_EINVAL;
    }
    const AVStream *st = in->fmt->streams[stream_index];
    const AVCodecParameters *par = st->codecpar;
    if (!par) {
        return LIN_FF_ERR_EINVAL;
    }
    if (out_media_type) *out_media_type = (int32_t)par->codec_type;
    if (out_codec_id) *out_codec_id = (int32_t)par->codec_id;
    if (out_width) *out_width = par->width;
    if (out_height) *out_height = par->height;
    if (out_sample_rate) *out_sample_rate = par->sample_rate;
    if (out_channels) {
#if LIBAVCODEC_VERSION_MAJOR >= 60
        *out_channels = par->ch_layout.nb_channels;
#else
        *out_channels = par->channels;
#endif
    }
    if (out_tb_num) *out_tb_num = st->time_base.num;
    if (out_tb_den) *out_tb_den = st->time_base.den;
    if (out_duration) *out_duration = st->duration;
    return LIN_FF_OK;
}

int32_t lin_ff_read_packet(
    void *ctx,
    int32_t *out_stream_index,
    int64_t *out_pts,
    int64_t *out_dts,
    int32_t *out_keyframe,
    uint8_t *out_buf,
    int32_t buf_cap,
    int32_t *out_len) {
    if (!ctx || !out_len || buf_cap < 0) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfInput *in = (LinFfInput *)ctx;
    if (!in->fmt || !in->pkt) {
        return LIN_FF_ERR_EINVAL;
    }
    if (!in->has_buffered_pkt) {
        int rc = av_read_frame(in->fmt, in->pkt);
        if (rc == AVERROR_EOF) {
            *out_len = 0;
            return LIN_FF_EOF;
        }
        if (rc < 0) {
            *out_len = 0;
            return rc;
        }
        in->has_buffered_pkt = 1;
    }
    int32_t sz = in->pkt->size;
    if (sz < 0) {
        av_packet_unref(in->pkt);
        in->has_buffered_pkt = 0;
        return LIN_FF_ERR_EINVAL;
    }
    *out_len = sz;
    if (sz > buf_cap || (sz > 0 && !out_buf)) {
        return LIN_FF_ERR_SMALL_BUF;
    }
    if (sz > 0) {
        memcpy(out_buf, in->pkt->data, (size_t)sz);
    }
    if (out_stream_index) *out_stream_index = in->pkt->stream_index;
    if (out_pts) *out_pts = in->pkt->pts;
    if (out_dts) *out_dts = in->pkt->dts;
    if (out_keyframe) *out_keyframe = (in->pkt->flags & AV_PKT_FLAG_KEY) ? 1 : 0;
    av_packet_unref(in->pkt);
    in->has_buffered_pkt = 0;
    return LIN_FF_OK;
}

int32_t lin_ff_decoder_open(int32_t codec_id, const char *hw_device, void **out_dec) {
    if (codec_id <= 0 || !out_dec) {
        return LIN_FF_ERR_EINVAL;
    }
    *out_dec = NULL;
    if (hw_device && hw_device[0] != '\0') {
        enum AVHWDeviceType hw = av_hwdevice_find_type_by_name(hw_device);
        if (hw == AV_HWDEVICE_TYPE_NONE) {
            return AVERROR(ENOSYS);
        }
    }
    const AVCodec *codec = avcodec_find_decoder((enum AVCodecID)codec_id);
    if (!codec) {
        return AVERROR_DECODER_NOT_FOUND;
    }
    LinFfDecoder *dec = (LinFfDecoder *)calloc(1, sizeof(LinFfDecoder));
    if (!dec) {
        return LIN_FF_ERR_NOMEM;
    }
    dec->ctx = avcodec_alloc_context3(codec);
    dec->pkt = av_packet_alloc();
    dec->frame = av_frame_alloc();
    if (!dec->ctx || !dec->pkt || !dec->frame) {
        void *tmp = (void *)dec;
        lin_ff_decoder_close(&tmp);
        return LIN_FF_ERR_NOMEM;
    }
    int rc = avcodec_open2(dec->ctx, codec, NULL);
    if (rc < 0) {
        void *tmp = (void *)dec;
        lin_ff_decoder_close(&tmp);
        return rc;
    }
    *out_dec = (void *)dec;
    return LIN_FF_OK;
}

void lin_ff_decoder_close(void **dec_ptr) {
    if (!dec_ptr || !*dec_ptr) {
        return;
    }
    LinFfDecoder *dec = (LinFfDecoder *)(*dec_ptr);
    *dec_ptr = NULL;
    if (dec->frame) av_frame_free(&dec->frame);
    if (dec->pkt) av_packet_free(&dec->pkt);
    if (dec->ctx) avcodec_free_context(&dec->ctx);
    free(dec);
}

int32_t lin_ff_send_packet(
    void *dec_ptr,
    const uint8_t *data,
    int32_t len,
    int64_t pts,
    int64_t dts) {
    if (!dec_ptr || len < 0 || (len > 0 && !data)) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfDecoder *dec = (LinFfDecoder *)dec_ptr;
    if (!dec->ctx || !dec->pkt) {
        return LIN_FF_ERR_EINVAL;
    }
    if (len == 0 && !data) {
        int rc = avcodec_send_packet(dec->ctx, NULL);
        if (rc == AVERROR_EOF) return LIN_FF_EOF;
        if (rc == AVERROR(EAGAIN)) return LIN_FF_AGAIN;
        return rc;
    }
    av_packet_unref(dec->pkt);
    int rc = av_new_packet(dec->pkt, len);
    if (rc < 0) {
        return rc;
    }
    if (len > 0) {
        memcpy(dec->pkt->data, data, (size_t)len);
    }
    dec->pkt->pts = pts;
    dec->pkt->dts = dts;
    rc = avcodec_send_packet(dec->ctx, dec->pkt);
    av_packet_unref(dec->pkt);
    if (rc == AVERROR_EOF) return LIN_FF_EOF;
    if (rc == AVERROR(EAGAIN)) return LIN_FF_AGAIN;
    return rc;
}

int32_t lin_ff_receive_frame(
    void *dec_ptr,
    int32_t *out_width,
    int32_t *out_height,
    int32_t *out_pix_fmt,
    int32_t *out_sample_rate,
    int32_t *out_channels,
    int32_t *out_nb_samples,
    int64_t *out_pts,
    uint8_t *out_buf,
    int32_t buf_cap,
    int32_t *out_len) {
    if (!dec_ptr || !out_len || buf_cap < 0) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfDecoder *dec = (LinFfDecoder *)dec_ptr;
    if (!dec->ctx || !dec->frame) {
        return LIN_FF_ERR_EINVAL;
    }
    av_frame_unref(dec->frame);
    dec->has_frame = 0;
    int rc = avcodec_receive_frame(dec->ctx, dec->frame);
    if (rc == AVERROR(EAGAIN)) {
        *out_len = 0;
        return LIN_FF_AGAIN;
    }
    if (rc == AVERROR_EOF) {
        *out_len = 0;
        return LIN_FF_EOF;
    }
    if (rc < 0) {
        *out_len = 0;
        return rc;
    }
    dec->has_frame = 1;
    const AVFrame *f = dec->frame;
    if (out_width) *out_width = f->width;
    if (out_height) *out_height = f->height;
    if (out_pix_fmt) *out_pix_fmt = f->format;
    if (out_sample_rate) *out_sample_rate = f->sample_rate;
#if LIBAVCODEC_VERSION_MAJOR >= 60
    int ch = f->ch_layout.nb_channels;
#else
    int ch = f->channels;
#endif
    if (out_channels) *out_channels = ch;
    if (out_nb_samples) *out_nb_samples = f->nb_samples;
    if (out_pts) *out_pts = f->pts;

    if (f->width > 0 && f->height > 0) {
        int needed = av_image_get_buffer_size((enum AVPixelFormat)f->format, f->width, f->height, 1);
        if (needed < 0) {
            return needed;
        }
        *out_len = needed;
        if (needed > buf_cap || !out_buf) {
            return LIN_FF_ERR_SMALL_BUF;
        }
        int copied = av_image_copy_to_buffer(
            out_buf, buf_cap,
            (const uint8_t *const *)f->data, f->linesize,
            (enum AVPixelFormat)f->format, f->width, f->height, 1);
        if (copied < 0) {
            return copied;
        }
        *out_len = copied;
        return LIN_FF_OK;
    }
    /* Audio frame copy (first plane or interleaved). */
    int bps = av_get_bytes_per_sample((enum AVSampleFormat)f->format);
    if (bps <= 0 || ch <= 0 || f->nb_samples <= 0) {
        *out_len = 0;
        return LIN_FF_OK;
    }
    int64_t total = (int64_t)f->nb_samples * (int64_t)ch * (int64_t)bps;
    if (total > INT32_MAX) {
        return LIN_FF_ERR_EINVAL;
    }
    *out_len = (int32_t)total;
    if ((int32_t)total > buf_cap || !out_buf) {
        return LIN_FF_ERR_SMALL_BUF;
    }
    if (av_sample_fmt_is_planar((enum AVSampleFormat)f->format)) {
        int64_t plane_bytes = (int64_t)f->nb_samples * (int64_t)bps;
        for (int c = 0; c < ch; c++) {
            if (!f->extended_data || !f->extended_data[c]) {
                return LIN_FF_ERR_EINVAL;
            }
            memcpy(out_buf + (size_t)c * (size_t)plane_bytes, f->extended_data[c], (size_t)plane_bytes);
        }
    } else {
        if (!f->data[0]) {
            return LIN_FF_ERR_EINVAL;
        }
        memcpy(out_buf, f->data[0], (size_t)total);
    }
    return LIN_FF_OK;
}

int32_t lin_ff_frame_to_rgba(
    void *dec_ptr,
    uint8_t *out_rgba,
    int32_t out_cap,
    int32_t *out_width,
    int32_t *out_height,
    int32_t *out_len) {
    if (!dec_ptr || !out_len || out_cap < 0) {
        return LIN_FF_ERR_EINVAL;
    }
    LinFfDecoder *dec = (LinFfDecoder *)dec_ptr;
    if (!dec->has_frame || !dec->frame || dec->frame->width <= 0 || dec->frame->height <= 0) {
        return LIN_FF_ERR_EINVAL;
    }
    const AVFrame *f = dec->frame;
    int64_t needed = (int64_t)f->width * (int64_t)f->height * 4;
    if (needed <= 0 || needed > INT32_MAX) {
        return LIN_FF_ERR_EINVAL;
    }
    if (out_width) *out_width = f->width;
    if (out_height) *out_height = f->height;
    *out_len = (int32_t)needed;
    if ((int32_t)needed > out_cap || !out_rgba) {
        return LIN_FF_ERR_SMALL_BUF;
    }
    struct SwsContext *sws = sws_getContext(
        f->width, f->height, (enum AVPixelFormat)f->format,
        f->width, f->height, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, NULL, NULL, NULL);
    if (!sws) {
        return LIN_FF_ERR_NOMEM;
    }
    uint8_t *dst_data[4] = { out_rgba, NULL, NULL, NULL };
    int dst_linesize[4] = { f->width * 4, 0, 0, 0 };
    int h = sws_scale(sws, (const uint8_t *const *)f->data, f->linesize, 0, f->height, dst_data, dst_linesize);
    sws_freeContext(sws);
    return (h == f->height) ? LIN_FF_OK : LIN_FF_ERR_EINVAL;
}

int32_t lin_ff_sws_scale_rgba(
    int32_t src_w,
    int32_t src_h,
    const uint8_t *src_rgba,
    int32_t dst_w,
    int32_t dst_h,
    uint8_t *dst_rgba,
    int32_t dst_cap) {
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0 || !src_rgba || !dst_rgba) {
        return LIN_FF_ERR_EINVAL;
    }
    int64_t dst_need = (int64_t)dst_w * (int64_t)dst_h * 4;
    if (dst_need <= 0 || dst_need > dst_cap) {
        return LIN_FF_ERR_SMALL_BUF;
    }
    struct SwsContext *sws = sws_getContext(
        src_w, src_h, AV_PIX_FMT_RGBA,
        dst_w, dst_h, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, NULL, NULL, NULL);
    if (!sws) {
        return LIN_FF_ERR_NOMEM;
    }
    const uint8_t *src_data[4] = { src_rgba, NULL, NULL, NULL };
    int src_linesize[4] = { src_w * 4, 0, 0, 0 };
    uint8_t *dst_data[4] = { dst_rgba, NULL, NULL, NULL };
    int dst_linesize[4] = { dst_w * 4, 0, 0, 0 };
    int h = sws_scale(sws, src_data, src_linesize, 0, src_h, dst_data, dst_linesize);
    sws_freeContext(sws);
    return (h == dst_h) ? LIN_FF_OK : LIN_FF_ERR_EINVAL;
}
