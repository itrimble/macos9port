#include "picture_decode.h"
#include "pdf_render.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static void fail(char *err, size_t n, const char *message) {
    if (err && n) snprintf(err, n, "%s", message);
}

int picture_decode_open_page(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    if (err && n) err[0] = 0;
    if (!path || !pixels || !w || !h) return -1;
    *pixels = NULL; *w = *h = 0;
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > INT64_C(256) * 1024 * 1024) {
        fail(err, n, "Not a readable image file."); return -1;
    }
    const char *dot = strrchr(path, '.');
    if (dot && !strcasecmp(dot, ".pdf")) return pdf_render_page(path, page, pixels, w, h, err, n);
    if (page != 1) { fail(err, n, "Still images have only one page."); return -1; }
    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, path, NULL, NULL) < 0) { fail(err, n, "Unknown image format."); return -1; }
    if (avformat_find_stream_info(fmt, NULL) < 0) { fail(err, n, "Could not read image metadata."); goto fail; }
    const AVCodec *codec = NULL;
    int stream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (stream < 0 || !codec) { fail(err, n, "No image stream."); goto fail; }
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx || avcodec_parameters_to_context(ctx, fmt->streams[stream]->codecpar) < 0 ||
        avcodec_open2(ctx, codec, NULL) < 0) {
        avcodec_free_context(&ctx); fail(err, n, "Image codec unavailable."); goto fail;
    }
    AVFrame *frame = av_frame_alloc();
    AVPacket *packet = av_packet_alloc();
    int got = 0;
    while (!got && av_read_frame(fmt, packet) >= 0) {
        if (packet->stream_index == stream) {
            if (avcodec_send_packet(ctx, packet) == 0 && avcodec_receive_frame(ctx, frame) == 0) got = 1;
        }
        av_packet_unref(packet);
    }
    av_packet_free(&packet);
    if (!got || frame->width < 1 || frame->height < 1 || frame->width > 4096 || frame->height > 4096) {
        av_frame_free(&frame); avcodec_free_context(&ctx);
        fail(err, n, "Image could not be decoded."); goto fail;
    }
    int width = frame->width, height = frame->height;
    struct SwsContext *sws = sws_getContext(width, height, frame->format, width, height,
                                            AV_PIX_FMT_BGRA, SWS_BILINEAR, NULL, NULL, NULL);
    uint32_t *out = sws ? malloc((size_t)width * (size_t)height * 4) : NULL;
    if (!sws || !out) {
        if (sws) sws_freeContext(sws);
        free(out); av_frame_free(&frame); avcodec_free_context(&ctx);
        fail(err, n, "Out of memory for the image."); goto fail;
    }
    uint8_t *dst[4] = {(uint8_t *)out, NULL, NULL, NULL};
    int dst_stride[4] = {width * 4, 0, 0, 0};
    sws_scale(sws, (const uint8_t *const *)frame->data, frame->linesize, 0, height, dst, dst_stride);
    sws_freeContext(sws);
    av_frame_free(&frame); avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    *pixels = out; *w = width; *h = height;
    return 0;
fail:
    avformat_close_input(&fmt);
    return -1;
}

int picture_decode_open(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    return picture_decode_open_page(path, 1, pixels, w, h, err, n);
}
