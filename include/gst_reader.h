#ifndef GST_READER_H
#define GST_READER_H

#include <string>
#include <iostream>
#include <atomic>

#include <gst/gst.h>
#include <gst/app/gstappsink.h>

// #include <rga/rga.h>
// #include <rga/rga_api.h>
// #include <rga/RgaUtils.h>

#include <opencv2/opencv.hpp>
#include <functional>
// #include <rga/rga_api.h>

//==================== CLASS: GstReader ====================//
// Đọc stream RTSP bằng GStreamer, nhận frame qua appsink

// Forward declaration
class GstStreamer;

class GstReader {
public:
    // Constructor & Destructor
    explicit GstReader(const std::string& name = "");
    ~GstReader();

    // Khởi tạo pipeline với URL RTSP
    void rtsp_init(const std::string& rtsp_url);

    // Dừng pipeline an toàn
    void stop();
    
    // Set web streamer và camera ID cho frame output
    void setWebStreamer(GstStreamer* streamer, int camera_id);
    
    // Get camera ID
    int getCameraId() const { return camera_id_; }
    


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
    GstElement* jpegenc;
    GstElement* sink;

    // Tên stream để log
    std::string stream_name;

    // Flag dừng pipeline
    std::atomic<bool> should_stop_{false};
    
    // Web streamer reference và camera ID
    GstStreamer* web_streamer_{nullptr};
    int camera_id_{-1};
};

#endif // GST_READER_H
