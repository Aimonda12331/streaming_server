#include "gst_reader.h"
#include "gst_streamer.h"
#include <iostream>
#include <chrono>

//==================== CONSTRUCTOR ====================//
// Khởi tạo class GstReader, gán các con trỏ về nullptr để an toàn bộ nhớ

GstReader::GstReader(const std::string& name)
    : pipeline(nullptr), src(nullptr), depay(nullptr), parse(nullptr), decode(nullptr), sink(nullptr), stream_name(name), should_stop_(false), web_streamer_(nullptr), camera_id_(-1) {}

//==================== DESTRUCTOR ====================//
// Đảm bảo giải phóng pipeline và các tài nguyên GStreamer khi đối tượng bị hủy

GstReader::~GstReader() {
    stop();
    if (pipeline) {
        gst_element_set_state(pipeline, GST_STATE_NULL);
        gst_object_unref(pipeline);
        pipeline = nullptr;
    }
    src = depay = parse = decode = sink = nullptr;
}

void GstReader::stop() {
    should_stop_.store(true);
}

//==================== SET WEB STREAMER ====================//
void GstReader::setWebStreamer(GstStreamer* streamer, int camera_id) {
    web_streamer_ = streamer;
    camera_id_ = camera_id;
}

//==================== CALLBACK: XỬ LÝ BUFFER ====================//
// Callback static được gọi khi appsink có sample mới (frame mới)
GstFlowReturn GstReader::onNewSample(GstAppSink* appsink, gpointer user_data) {
    GstReader* self = reinterpret_cast<GstReader*>(user_data);
    static thread_local size_t frame_count = 0;
    frame_count++;
    GstSample* sample = gst_app_sink_pull_sample(appsink);
    if (!sample) {
        std::cerr << "[ERROR] Sample null" << std::endl;
        return GST_FLOW_OK;
    }
    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstCaps* caps = gst_sample_get_caps(sample);
    GstStructure* s = gst_caps_get_structure(caps, 0);
    int width = 0, height = 0;
    gst_structure_get_int(s, "width", &width);
    gst_structure_get_int(s, "height", &height);

    GstMapInfo map;
if (gst_buffer_map(buffer, &map, GST_MAP_READ)) {
    std::cout << "[" << self->stream_name << "] "
              << " | size: " << width << "x" << height
              << " | data size: " << map.size << std::endl;

    if (self->web_streamer_ && self->camera_id_ >= 0) {
        try {
            cv::Mat frame;
            if (width > 0 && height > 0) {
                // Chuyển đổi từ YUV (I420) sang BGR bằng OpenCV
                cv::Mat yuv(height * 3 / 2, width, CV_8UC1, map.data);
                cv::cvtColor(yuv, frame, cv::COLOR_YUV2BGR_I420);

                // Gửi tới web streamer
                self->web_streamer_->updateFrame(frame, self->camera_id_);
            }
        } catch (const std::exception& e) {
            std::cerr << "[ERROR] Failed to convert frame: " << e.what() << std::endl;
        }
    }

    gst_buffer_unmap(buffer, &map);
}
gst_sample_unref(sample);
return GST_FLOW_OK;
}

//==================== CALLBACK: XỬ LÝ PAD ĐỘNG ====================//
// Callback static được gọi khi rtspsrc tạo pad động (luồng video mới)
void GstReader::onPadAdded(GstElement* src, GstPad* new_pad, gpointer data) {
    
    GstElement* depay = static_cast<GstElement*>(data);

    GstPad* sink_pad = gst_element_get_static_pad(depay, "sink");
    if (gst_pad_is_linked(sink_pad)) {
        gst_object_unref(sink_pad);
        return;
    }
    if (gst_pad_link(new_pad, sink_pad) != GST_PAD_LINK_OK)
        std::cerr << "[ERROR] Không thể nối pad rtspsrc → depay" << std::endl;
    else
        std::cout << "[INFO] Pad RTSP nối thành công!" << std::endl;
    gst_object_unref(sink_pad);
}

//==================== START PIPELINE ====================//
// Khởi tạo pipeline GStreamer với RTSP URL và chạy luôn (set PLAYING, lắng nghe sự kiện)

void GstReader::rtsp_init(const std::string& rtsp_url) {
    // 1️⃣ Tạo pipeline và các element


    std::cout << "[DEBUG] Tạo pipeline và các element..." << std::endl;
    pipeline = gst_pipeline_new("rtsp-pipeline");
        if (!pipeline) { std::cerr << "[ERROR] pipeline nullptr" << std::endl; return; }
    src      = gst_element_factory_make("rtspsrc", "source");
        if (!src) { std::cerr << "[ERROR] src nullptr" << std::endl; return; }
    depay    = gst_element_factory_make("rtph264depay", "depay");
        if (!depay) { std::cerr << "[ERROR] depay nullptr" << std::endl; return; }
    parse    = gst_element_factory_make("h264parse", "parse");
        if (!parse) { std::cerr << "[ERROR] parse nullptr" << std::endl; return; }
    decode   = gst_element_factory_make("mppvideodec", "decoder");
        if (!decode) { std::cerr << "[ERROR] decode nullptr" << std::endl; return; }
    sink     = gst_element_factory_make("appsink", "appsink");
    // sink     = gst_element_factory_make("ximagesink", "ximagesink");
        if (!sink) { std::cerr << "[ERROR] sink nullptr" << std::endl; return; }
 
    // 2️⃣ Cấu hình các element
    g_object_set(G_OBJECT(src), "location", rtsp_url.c_str(), "protocols", 4, "latency", 10, nullptr);
    // mpph264enc: remove invalid 'bitrate' property, set valid ones if needed
    // udpsink: only set valid properties
    // g_object_set(G_OBJECT(sink), "host", "127.0.0.1", "port", 5000, "sync", FALSE, nullptr); ////dùng cho udpsink
    g_object_set(G_OBJECT(decode), "dma-feature", TRUE, nullptr);
    GstCaps* dmabuf_caps = gst_caps_from_string("video/x-raw(memory:DMABuf)");
    // GstCaps* dmabuf_caps = gst_caps_from_string("video/x-raw,format=NV12,width=640,height=480");
    g_object_set(G_OBJECT(sink), "caps", dmabuf_caps, nullptr);
    gst_caps_unref(dmabuf_caps);
    g_object_set(G_OBJECT(sink), "emit-signals", TRUE, "sync", FALSE, "max-buffers", 10 , "drop", TRUE, nullptr);                 ////dùng cho appsink
    // g_object_set(G_OBJECT(sink), "sync", FALSE, nullptr);                                       ////dùng cho ximagesink
    // 3️⃣ Thêm các element vào pipeline
    // gst_bin_add_many(GST_BIN(pipeline), src, depay, parse, decode, convert, sink, nullptr);
      gst_bin_add_many(GST_BIN(pipeline), src, depay, parse, decode, sink, nullptr);
    // gst_bin_add_many(GST_BIN(pipeline), src, depay, parse, decode, convert, encode, pay, sink, nullptr);

    // 4️⃣ Nối phần cố định (không bao gồm rtspsrc vì pad động)
    // if (!gst_element_link_many(depay, parse, decode, convert, sink, nullptr)) {
    //     std::cerr << "[ERROR] Lỗi nối phần tử pipeline." << std::endl;
    //     return;
    // }

        if (!gst_element_link_many(depay, parse, decode, sink, nullptr)) {
        std::cerr << "[ERROR] Lỗi nối phần tử pipeline." << std::endl;
        return;
    }

    // 5️⃣ Gắn callback
    g_signal_connect(src, "pad-added", G_CALLBACK(GstReader::onPadAdded), depay);
    g_signal_connect(sink, "new-sample", G_CALLBACK(GstReader::onNewSample), this);
    // Do NOT connect new-sample to udpsink

    // 6️⃣ Chạy pipeline
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    std::cout << "[" << stream_name << "] Pipeline đang chạy..." << std::endl;

    //vòng lặp xử lý các thông điệp (messages) từ GStreamer bus.
    GstBus* bus = gst_element_get_bus(pipeline);
    bool running = true;
    while (running && !should_stop_.load()) {
        GstMessage* msg = gst_bus_timed_pop_filtered(
            bus,
            100 * GST_MSECOND,
            (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS | GST_MESSAGE_WARNING)
        );
        if (msg != nullptr) {
            switch (GST_MESSAGE_TYPE(msg)) {
                case GST_MESSAGE_ERROR: {
                    GError* err = nullptr;
                    gchar* debug = nullptr;
                    gst_message_parse_error(msg, &err, &debug);
                    if (err) {
                        std::cerr << "[GSTREAMER][ERROR] " << err->message << std::endl;
                        g_clear_error(&err);
                    } else {
                        std::cerr << "[GSTREAMER][ERROR] (no message)" << std::endl;
                    }
                    if (debug) {
                        std::cerr << "[GSTREAMER][DEBUG] " << debug << std::endl;
                        g_free(debug);
                    }
                    running = false;
                    break;
                }
                case GST_MESSAGE_WARNING: {
                    GError* warn = nullptr;
                    gchar* debug = nullptr;
                    gst_message_parse_warning(msg, &warn, &debug);
                    if (warn) {
                        std::cerr << "[GSTREAMER][WARNING] " << warn->message << std::endl;
                        g_clear_error(&warn);
                    } else {
                        std::cerr << "[GSTREAMER][WARNING] (no message)" << std::endl;
                    }
                    if (debug) {
                        std::cerr << "[GSTREAMER][DEBUG] " << debug << std::endl;
                        g_free(debug);
                    }
                    break;
                }
                case GST_MESSAGE_EOS:
                    std::cout << "[" << stream_name << "] Kết thúc stream." << std::endl;
                    running = false;
                    break;
                default:
                    break;
            }
            gst_message_unref(msg); //giải phóng
        }
    }

    //giải phóng dữ liệu 
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(bus);
}
