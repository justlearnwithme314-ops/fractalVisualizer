// VideoDecoder.cpp - FFmpeg-based video decoding

#include "video/VideoDecoder.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavdevice/avdevice.h>
}

#include <iostream>
#include <cstring>
#include <mutex>

namespace Fractal {

struct VideoDecoder::FFmpegState {
    AVFormatContext* formatCtx = nullptr;
    AVCodecContext* codecCtx = nullptr;
    SwsContext* swsCtx = nullptr;
    AVFrame* frame = nullptr;
    AVPacket* packet = nullptr;
    int videoStreamIdx = -1;
    int swsSrcW = 0, swsSrcH = 0, swsSrcFmt = -1;
    bool flushed = false;
};

VideoDecoder::VideoDecoder() {
    static std::once_flag once;
    std::call_once(once, [] { avformat_network_init(); avdevice_register_all(); });
}

VideoDecoder::~VideoDecoder() {
    close();
}

std::vector<std::string> VideoDecoder::listCaptureDevices() {
    std::vector<std::string> names;
    VideoDecoder init;   // makes sure avdevice is registered
    const AVInputFormat* fmt = av_find_input_format("dshow");
    if (!fmt) return names;
    AVDeviceInfoList* list = nullptr;
    if (avdevice_list_input_sources(fmt, nullptr, nullptr, &list) >= 0 && list) {
        for (int i = 0; i < list->nb_devices; i++) {
            const AVDeviceInfo* d = list->devices[i];
            bool isVideo = false;
            for (int k = 0; k < d->nb_media_types; k++)
                if (d->media_types[k] == AVMEDIA_TYPE_VIDEO) isVideo = true;
            if (isVideo && d->device_description) names.push_back(d->device_description);
        }
        avdevice_free_list_devices(&list);
    }
    return names;
}

bool VideoDecoder::open(const std::string& url, const std::string& inputFormat,
                        const std::vector<std::pair<std::string, std::string>>& options) {
    close();
    m_state = new FFmpegState();

    AVDictionary* opts = nullptr;
    const AVInputFormat* fmt = nullptr;
    if (!inputFormat.empty()) {
        fmt = av_find_input_format(inputFormat.c_str());
        if (!fmt) {
            std::cerr << "[VideoDecoder] Input format not available: " << inputFormat << std::endl;
            close();
            return false;
        }
    } else if (url.find("://") != std::string::npos) {
        // Reconnect on dropped network streams
        av_dict_set(&opts, "reconnect", "1", 0);
        av_dict_set(&opts, "reconnect_streamed", "1", 0);
        av_dict_set(&opts, "reconnect_delay_max", "5", 0);
        av_dict_set(&opts, "rw_timeout", "15000000", 0);   // 15 s
    }
    for (const auto& kv : options) av_dict_set(&opts, kv.first.c_str(), kv.second.c_str(), 0);

    int ret = avformat_open_input(&m_state->formatCtx, url.c_str(), fmt, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        char err[256];
        av_strerror(ret, err, sizeof(err));
        std::cerr << "[VideoDecoder] Failed to open input: " << err << std::endl;
        close();
        return false;
    }

    if (avformat_find_stream_info(m_state->formatCtx, nullptr) < 0) {
        std::cerr << "[VideoDecoder] Failed to find stream info" << std::endl;
        close();
        return false;
    }

    m_state->videoStreamIdx = av_find_best_stream(m_state->formatCtx, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (m_state->videoStreamIdx < 0) {
        std::cerr << "[VideoDecoder] No video stream found" << std::endl;
        close();
        return false;
    }

    AVStream* stream = m_state->formatCtx->streams[m_state->videoStreamIdx];
    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        std::cerr << "[VideoDecoder] Unsupported codec" << std::endl;
        close();
        return false;
    }

    m_state->codecCtx = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(m_state->codecCtx, stream->codecpar);
    m_state->codecCtx->thread_count = 0;   // auto
    if (avcodec_open2(m_state->codecCtx, codec, nullptr) < 0) {
        std::cerr << "[VideoDecoder] Failed to open codec" << std::endl;
        close();
        return false;
    }

    m_width = m_state->codecCtx->width;
    m_height = m_state->codecCtx->height;
    m_codecName = codec->name;
    if (m_width <= 0 || m_height <= 0) {
        std::cerr << "[VideoDecoder] Invalid video size" << std::endl;
        close();
        return false;
    }

    AVRational fr = stream->avg_frame_rate;
    if (fr.den > 0 && fr.num > 0) m_fps = av_q2d(fr);
    else if (stream->r_frame_rate.den > 0) m_fps = av_q2d(stream->r_frame_rate);

    if (m_state->formatCtx->duration != AV_NOPTS_VALUE && m_state->formatCtx->duration > 0) {
        m_duration = static_cast<double>(m_state->formatCtx->duration) / AV_TIME_BASE;
    }

    m_state->frame = av_frame_alloc();
    m_state->packet = av_packet_alloc();
    m_frameRGB.assign(static_cast<size_t>(m_width) * m_height * 3, 0);

    m_isOpen = true;
    std::cout << "[VideoDecoder] Opened: " << m_width << "x" << m_height
              << " @ " << m_fps << " fps, codec: " << m_codecName << std::endl;
    return true;
}

void VideoDecoder::close() {
    if (m_state) {
        if (m_state->swsCtx) sws_freeContext(m_state->swsCtx);
        if (m_state->frame) av_frame_free(&m_state->frame);
        if (m_state->packet) av_packet_free(&m_state->packet);
        if (m_state->codecCtx) avcodec_free_context(&m_state->codecCtx);
        if (m_state->formatCtx) avformat_close_input(&m_state->formatCtx);
        delete m_state;
        m_state = nullptr;
    }
    m_isOpen = false;
}

bool VideoDecoder::decodeNextFrame() {
    if (!m_isOpen || !m_state) return false;
    FFmpegState& s = *m_state;

    for (;;) {
        int ret = avcodec_receive_frame(s.codecCtx, s.frame);
        if (ret == 0) break;   // got a frame
        if (ret == AVERROR_EOF) return false;
        if (ret != AVERROR(EAGAIN)) return false;

        // Need more input
        if (s.flushed) return false;
        ret = av_read_frame(s.formatCtx, s.packet);
        if (ret < 0) {
            avcodec_send_packet(s.codecCtx, nullptr);   // flush decoder
            s.flushed = true;
            continue;
        }
        if (s.packet->stream_index == s.videoStreamIdx) {
            avcodec_send_packet(s.codecCtx, s.packet);
        }
        av_packet_unref(s.packet);
    }

    // (Re)create the scaler if the frame format/size changed
    AVFrame* f = s.frame;
    if (!s.swsCtx || f->width != s.swsSrcW || f->height != s.swsSrcH || f->format != s.swsSrcFmt) {
        if (s.swsCtx) sws_freeContext(s.swsCtx);
        s.swsCtx = sws_getContext(f->width, f->height, static_cast<AVPixelFormat>(f->format),
                                  m_width, m_height, AV_PIX_FMT_RGB24,
                                  SWS_BILINEAR, nullptr, nullptr, nullptr);
        s.swsSrcW = f->width; s.swsSrcH = f->height; s.swsSrcFmt = f->format;
        if (!s.swsCtx) return false;
    }

    uint8_t* dst[4] = {m_frameRGB.data(), nullptr, nullptr, nullptr};
    int dstStride[4] = {m_width * 3, 0, 0, 0};
    sws_scale(s.swsCtx, f->data, f->linesize, 0, f->height, dst, dstStride);

    AVStream* stream = s.formatCtx->streams[s.videoStreamIdx];
    if (f->best_effort_timestamp != AV_NOPTS_VALUE) {
        m_currentTime = f->best_effort_timestamp * av_q2d(stream->time_base);
    }
    av_frame_unref(f);
    return true;
}

bool VideoDecoder::seek(double time) {
    if (!m_isOpen || !m_state) return false;
    int64_t ts = static_cast<int64_t>(time * AV_TIME_BASE);
    if (av_seek_frame(m_state->formatCtx, -1, ts, AVSEEK_FLAG_BACKWARD) < 0) return false;
    avcodec_flush_buffers(m_state->codecCtx);
    m_state->flushed = false;
    return true;
}

} // namespace Fractal
