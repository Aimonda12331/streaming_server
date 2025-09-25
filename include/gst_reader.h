#ifndef GST_READER_H
#define GST_READER_H

#include <gst/gst.h>
#include <gst/app/gstappsink.h>
#include <string>
#include <iostream>
#include <atomic>

//==================== CLASS: GstReader ====================//
// Đọc stream RTSP bằng GStreamer, nhận frame qua appsink

class GstReader {
public:
    // Constructor & Destructor
    explicit GstReader(const std::string& name = "");
    ~GstReader();

    // Khởi tạo pipeline với URL RTSP
    void rtsp_init(const std::string& rtsp_url);

    // Dừng pipeline an toàn
    void stop();

private:
    // Callback static cho appsink (nhận frame mới)
    static GstFlowReturn onNewSample(GstAppSink* appsink, gpointer user_data);
    // Callback static cho rtspsrc (pad động)
    static void onPadAdded(GstElement* src, GstPad* new_pad, gpointer data);

    // Các element của pipeline
    GstElement* pipeline;
    GstElement* src;
    GstElement* depay;
    GstElement* parse;
    GstElement* decode;
    GstElement* convert;
    GstElement* sink;

    // Tên stream để log
    std::string stream_name;

    // Flag dừng pipeline
    std::atomic<bool> should_stop_{false};
};

#endif // GST_READER_H
