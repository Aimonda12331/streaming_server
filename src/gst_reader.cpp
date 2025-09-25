#include "gst_reader.h"
#include <iostream>
#include <chrono>

//==================== CONSTRUCTOR ====================//
// Khởi tạo class GstReader, gán các con trỏ về nullptr để an toàn bộ nhớ

GstReader::GstReader(const std::string& name)
    : pipeline(nullptr), src(nullptr), depay(nullptr), parse(nullptr), decode(nullptr), convert(nullptr), sink(nullptr), stream_name(name), should_stop_(false) {}

//==================== DESTRUCTOR ====================//
// Đảm bảo giải phóng pipeline và các tài nguyên GStreamer khi đối tượng bị hủy

GstReader::~GstReader() {
    stop();
    if (pipeline) {
        gst_element_set_state(pipeline, GST_STATE_NULL);
        gst_object_unref(pipeline);
        pipeline = nullptr;
    }
    src = depay = parse = decode = convert = sink = nullptr;
}

void GstReader::stop() {
    should_stop_.store(true);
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
        // In thông tin frame: số thứ tự, tên stream, kích thước, data size
    std::cout << "[" << self->stream_name << "] "
        //   << "Frame #" << frame_count
          << " | size: " << width << "x" << height
          << " | data size: " << map.size << std::endl;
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
    pipeline = gst_pipeline_new("rtsp-pipeline");
    src      = gst_element_factory_make("rtspsrc", "source");
    depay    = gst_element_factory_make("rtph264depay", "depay");
    parse    = gst_element_factory_make("h264parse", "parse");
    decode   = gst_element_factory_make("mppvideodec", "decoder");
    convert  = gst_element_factory_make("videoconvert", "convert");
    sink     = gst_element_factory_make("appsink", "appsink");

    if (!pipeline || !src || !depay || !parse || !decode || !convert || !sink) {
        std::cerr << "[ERROR] Không thể tạo element GStreamer." << std::endl;
        return;
    }

    // 2️⃣ Cấu hình các element
    g_object_set(G_OBJECT(src), "location", rtsp_url.c_str(), "protocols", 4, "latency", 30, nullptr);
    g_object_set(G_OBJECT(sink), "emit-signals", TRUE, "sync", FALSE, "max-buffers", 1, "drop", FALSE, nullptr);

    // 3️⃣ Thêm các element vào pipeline
    gst_bin_add_many(GST_BIN(pipeline), src, depay, parse, decode, convert, sink, nullptr);

    // 4️⃣ Nối phần cố định (không bao gồm rtspsrc vì pad động)
    if (!gst_element_link_many(depay, parse, decode, convert, sink, nullptr)) {
        std::cerr << "[ERROR] Lỗi nối phần tử pipeline." << std::endl;
        return;
    }

    // 5️⃣ Gắn callback
    g_signal_connect(src, "pad-added", G_CALLBACK(GstReader::onPadAdded), depay);
    g_signal_connect(sink, "new-sample", G_CALLBACK(GstReader::onNewSample), this);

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
