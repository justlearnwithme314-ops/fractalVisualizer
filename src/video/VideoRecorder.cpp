// VideoRecorder.cpp - FFmpeg MP4 video encoder (GL texture -> YUV420P)

#include "video/VideoRecorder.h"
#include "core/GL.h"

#ifdef FRACTAL_HAS_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#endif

#include <algorithm>
#include <iostream>

namespace Fractal {

#ifdef FRACTAL_HAS_FFMPEG

struct VideoRecorder::Impl {
    AVFormatContext* fmtCtx = nullptr;
    AVCodecContext* codecCtx = nullptr;
    AVStream* stream = nullptr;
    AVFrame* frame = nullptr;
    AVPacket* pkt = nullptr;
    SwsContext* sws = nullptr;
    int swsSrcW = 0, swsSrcH = 0;
};

VideoRecorder::VideoRecorder() : m_impl(std::make_unique<Impl>()) {}
VideoRecorder::~VideoRecorder() { stop(); }
bool VideoRecorder::isAvailable() { return true; }

static bool drainEncoder(VideoRecorder::Impl* impl) {
    while (true) {
        int r = avcodec_receive_packet(impl->codecCtx, impl->pkt);
        if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return true;
        if (r < 0) return false;
        av_packet_rescale_ts(impl->pkt, impl->codecCtx->time_base, impl->stream->time_base);
        impl->pkt->stream_index = impl->stream->index;
        int w = av_interleaved_write_frame(impl->fmtCtx, impl->pkt);
        av_packet_unref(impl->pkt);
        if (w < 0) return false;
    }
}

bool VideoRecorder::start(const std::string& path, int width, int height, int fps, int bitrateKbps) {
    stop();
    m_lastError.clear();
    m_width = std::max(16, width & ~1);
    m_height = std::max(16, height & ~1);
    m_fps = std::clamp(fps, 1, 120);
    m_frameCount = 0;
    m_path = path;

    if (avformat_alloc_output_context2(&m_impl->fmtCtx, nullptr, nullptr, path.c_str()) < 0 || !m_impl->fmtCtx) {
        m_lastError = "Failed to allocate output format for " + path;
        stop();
        return false;
    }

    const AVCodec* codec = nullptr;
    static const char* kCandidates[] = {"libx264", "h264_mf", "mpeg4", "mjpeg"};
    for (const char* name : kCandidates) {
        codec = avcodec_find_encoder_by_name(name);
        if (codec) break;
    }
    if (!codec) codec = avcodec_find_encoder(m_impl->fmtCtx->oformat->video_codec);
    if (!codec) {
        m_lastError = "No suitable video encoder found in FFmpeg";
        stop();
        return false;
    }

    m_impl->stream = avformat_new_stream(m_impl->fmtCtx, nullptr);
    if (!m_impl->stream) { m_lastError = "avformat_new_stream failed"; stop(); return false; }

    m_impl->codecCtx = avcodec_alloc_context3(codec);
    if (!m_impl->codecCtx) { m_lastError = "avcodec_alloc_context3 failed"; stop(); return false; }

    m_impl->codecCtx->codec_id = codec->id;
    m_impl->codecCtx->width = m_width;
    m_impl->codecCtx->height = m_height;
    m_impl->codecCtx->time_base = AVRational{1, m_fps};
    m_impl->codecCtx->framerate = AVRational{m_fps, 1};
    m_impl->codecCtx->gop_size = m_fps;
    m_impl->codecCtx->max_b_frames = (codec->id == AV_CODEC_ID_MJPEG) ? 0 : 1;
    m_impl->codecCtx->bit_rate = int64_t(std::max(500, bitrateKbps)) * 1000;
    m_impl->codecCtx->pix_fmt = (codec->id == AV_CODEC_ID_MJPEG) ? AV_PIX_FMT_YUVJ420P : AV_PIX_FMT_YUV420P;
    if (m_impl->fmtCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_impl->codecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    if (std::string(codec->name) == "libx264") {
        av_opt_set(m_impl->codecCtx->priv_data, "preset", "fast", 0);
        av_opt_set(m_impl->codecCtx->priv_data, "crf", "20", 0);
    }

    if (avcodec_open2(m_impl->codecCtx, codec, nullptr) < 0) {
        m_lastError = std::string("avcodec_open2 failed for ") + codec->name;
        stop();
        return false;
    }

    if (avcodec_parameters_from_context(m_impl->stream->codecpar, m_impl->codecCtx) < 0) {
        m_lastError = "avcodec_parameters_from_context failed";
        stop();
        return false;
    }
    m_impl->stream->time_base = m_impl->codecCtx->time_base;

    if (!(m_impl->fmtCtx->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&m_impl->fmtCtx->pb, path.c_str(), AVIO_FLAG_WRITE) < 0) {
            m_lastError = "Cannot open output file: " + path;
            stop();
            return false;
        }
    }

    if (avformat_write_header(m_impl->fmtCtx, nullptr) < 0) {
        m_lastError = "avformat_write_header failed";
        stop();
        return false;
    }

    m_impl->frame = av_frame_alloc();
    m_impl->frame->format = m_impl->codecCtx->pix_fmt;
    m_impl->frame->width = m_width;
    m_impl->frame->height = m_height;
    if (av_frame_get_buffer(m_impl->frame, 32) < 0) {
        m_lastError = "av_frame_get_buffer failed";
        stop();
        return false;
    }
    m_impl->pkt = av_packet_alloc();
    m_recording = true;
    std::cout << "[VideoRecorder] Recording " << m_width << "x" << m_height << " @ " << m_fps
              << " fps (" << codec->name << ") -> " << path << std::endl;
    return true;
}

bool VideoRecorder::writeFrameFromTexture(uint32_t glTexture, int texW, int texH) {
    if (!m_recording || !glTexture || texW <= 0 || texH <= 0) return false;
    if (av_frame_make_writable(m_impl->frame) < 0) return false;

    m_rgbaBuf.resize(static_cast<size_t>(texW) * texH * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, glTexture);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_rgbaBuf.data());
    glBindTexture(GL_TEXTURE_2D, 0);

    if (!m_impl->sws || m_impl->swsSrcW != texW || m_impl->swsSrcH != texH) {
        if (m_impl->sws) sws_freeContext(m_impl->sws);
        m_impl->sws = sws_getContext(texW, texH, AV_PIX_FMT_RGBA,
                                     m_width, m_height, m_impl->codecCtx->pix_fmt,
                                     SWS_BILINEAR, nullptr, nullptr, nullptr);
        m_impl->swsSrcW = texW;
        m_impl->swsSrcH = texH;
    }
    if (!m_impl->sws) return false;

    // Flip vertically: GL texture row 0 is bottom, video row 0 is top
    const uint8_t* srcSlice[1] = { m_rgbaBuf.data() + static_cast<size_t>(texH - 1) * texW * 4 };
    const int srcStride[1] = { -texW * 4 };
    sws_scale(m_impl->sws, srcSlice, srcStride, 0, texH, m_impl->frame->data, m_impl->frame->linesize);

    m_impl->frame->pts = m_frameCount++;
    if (avcodec_send_frame(m_impl->codecCtx, m_impl->frame) < 0) return false;
    return drainEncoder(m_impl.get());
}

void VideoRecorder::stop() {
    if (m_recording && m_impl && m_impl->codecCtx && m_impl->fmtCtx) {
        avcodec_send_frame(m_impl->codecCtx, nullptr);
        drainEncoder(m_impl.get());
        av_write_trailer(m_impl->fmtCtx);
        std::cout << "[VideoRecorder] Saved " << m_frameCount << " frames -> " << m_path << std::endl;
    }
    m_recording = false;
    if (m_impl) {
        if (m_impl->sws) { sws_freeContext(m_impl->sws); m_impl->sws = nullptr; }
        if (m_impl->pkt) { av_packet_free(&m_impl->pkt); }
        if (m_impl->frame) { av_frame_free(&m_impl->frame); }
        if (m_impl->codecCtx) { avcodec_free_context(&m_impl->codecCtx); }
        if (m_impl->fmtCtx) {
            if (!(m_impl->fmtCtx->oformat->flags & AVFMT_NOFILE) && m_impl->fmtCtx->pb) {
                avio_closep(&m_impl->fmtCtx->pb);
            }
            avformat_free_context(m_impl->fmtCtx);
            m_impl->fmtCtx = nullptr;
        }
        m_impl->stream = nullptr;
        m_impl->swsSrcW = m_impl->swsSrcH = 0;
    }
}

#else

struct VideoRecorder::Impl {};
VideoRecorder::VideoRecorder() = default;
VideoRecorder::~VideoRecorder() = default;
bool VideoRecorder::isAvailable() { return false; }
bool VideoRecorder::start(const std::string&, int, int, int, int) { m_lastError = "Built without FFmpeg"; return false; }
bool VideoRecorder::writeFrameFromTexture(uint32_t, int, int) { return false; }
void VideoRecorder::stop() { m_recording = false; }

#endif

} // namespace Fractal
