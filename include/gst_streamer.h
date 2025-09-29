#ifndef GST_STREAMER_H
#define GST_STREAMER_H

#include <crow.h>
#include <opencv2/opencv.hpp>
#include <vector>
#include <memory>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>

class GstStreamer {
private:
    std::unique_ptr<crow::SimpleApp> app;
    std::unique_ptr<std::thread> server_thread;
    std::atomic<bool> server_running{false};
    
    int num_cams;
    std::vector<std::mutex> frame_mutexes;
    std::vector<std::vector<uchar>> jpeg_buffers;
    std::vector<bool> frames_ready;
    std::vector<std::chrono::steady_clock::time_point> last_update_times;
    std::vector<double> fps;

public:
    GstStreamer(int num_cams);
    ~GstStreamer();
    
    void startWebServer(int port = 8080);
    void stopWebServer();
    void updateFrame(const cv::Mat& frame, int camera_id);
    bool isServerRunning() const { return server_running; }
    void killPort(int port);
};

#endif // GST_STREAMER_H