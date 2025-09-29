#include "gst_streamer.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdlib>

using namespace std::chrono_literals;

GstStreamer::GstStreamer(int num_cams)
    : num_cams(num_cams),
      frame_mutexes(num_cams),
      jpeg_buffers(num_cams),
      frames_ready(num_cams, false),
      last_update_times(num_cams),
      fps(num_cams, 0.0) {
    app = std::make_unique<crow::SimpleApp>();
    crow::logger::setLogLevel(crow::LogLevel::Warning);
}

GstStreamer::~GstStreamer() {
     std::cout << "[GstStreamer] Destructor called, stopping web server..." << std::endl;
    stopWebServer();
}

void GstStreamer::startWebServer(int port) {
    if (server_running) {
        std::cout << "Web server already running" << std::endl;
        return;
    }

    // Route for each camera
    CROW_ROUTE((*app), "/stream/<int>")([this](int camera_id) {
        if (camera_id < 0 || camera_id >= num_cams) {
            return crow::response(404, "Invalid camera ID");
        }
        std::lock_guard<std::mutex> lock(frame_mutexes[camera_id]);
        if (!frames_ready[camera_id] || jpeg_buffers[camera_id].empty()) {
            return crow::response(404, "No frame available for this camera");
        }
        crow::response res;
        res.set_header("Content-Type", "image/jpeg");
        res.set_header("Cache-Control", "no-cache");
        res.set_header("Access-Control-Allow-Origin", "*");
        res.body = std::string(jpeg_buffers[camera_id].begin(), jpeg_buffers[camera_id].end());
        return res;
    });

    // Dynamic HTML page
    CROW_ROUTE((*app), "/")([this](const crow::request&) {
        std::ostringstream html;
        html << "<!DOCTYPE html><html><head><title>Multi-Camera Stream</title><style>body{background:#f0f0f0;font-family:Arial;}";
        html << ".container{display:flex;flex-wrap:wrap;gap:20px;justify-content:center;}";
        html << ".stream-box{border:2px solid #333;border-radius:8px;box-shadow:0 4px 8px rgba(0,0,0,0.3);padding:10px;background:#fff;}img{max-width:100%;height:auto;display:block;}h1{color:#333;}h2{color:#555;}</style></head><body>";
        html << "<h1>Multi-Camera Stream</h1><div class='container'>";
        for (int i = 0; i < num_cams; ++i) {
            html << "<div class='stream-box'><h2>Camera " << i << "</h2>";
            html << "<img id='stream" << i << "' src='/stream/" << i << "' alt='Camera " << i << " Stream'></div>";
        }
        html << "</div><script>";
        html << "function refreshImage(id){const img=document.getElementById('stream'+id);img.src='/stream/'+id+'?'+new Date().getTime();}";
        html << "for(let i=0;i<" << num_cams << ";++i){setInterval(()=>refreshImage(i),100);document.getElementById('stream'+i).onerror=function(){setTimeout(()=>refreshImage(i),1000);};}";
        html << "</script></body></html>";
        return crow::response(200, html.str());
    });

    server_thread = std::make_unique<std::thread>([this, port]() {
        try {
            app->port(port).multithreaded().run();
            // app->port(port).run(); 
        } catch (const std::exception& e) {
            std::cerr << "Web server error: " << e.what() << std::endl;
        }
    });
    server_running = true;
    std::cout << "Web server started on port " << port << std::endl;
    std::cout << "Access stream at: http://localhost:" << port << std::endl;
}

void GstStreamer::stopWebServer() {
    if (!server_running) return;
    server_running = false;
    if (app) app->stop();
    if (server_thread && server_thread->joinable()) {
        // Thêm timeout join to avoind infinite loop
        // using namespace std::chrono_literals;
        // auto start = std::chrono::steady_clock::now();
        // while (server_thread->joinable()) {
        //     if (std::chrono::steady_clock::now() - start > 3s) {
        //         std::cerr << "Web server thread did not stop after 3s, force exit may be needed!" << std::endl;
        //         break;
        //     }
        //     std::this_thread::sleep_for(100ms);
        // }
        // try {
        //     server_thread->join();
        // } catch (const std::exception& e) {
        //     std::cerr << "Exception when joining web server thread: " << e.what() << std::endl;
        // }
        auto start = std::chrono::steady_clock::now();
        while (server_thread->joinable()) {
            if (std::chrono::steady_clock::now() - start > 10s) {  // Tăng timeout
                std::cerr << "Timeout joining server thread. Detaching..." << std::endl;
                server_thread->detach();  // Detach để process exit, nhưng có thể leak
                break;
            }
            std::this_thread::sleep_for(100ms);
        }
        if (server_thread->joinable()) {
            try { server_thread->join(); } catch (...) {}
        }
    }
    std::cout << "Web server stopped" << std::endl;
}

void GstStreamer::updateFrame(const cv::Mat& frame, int camera_id) {
    if (!server_running || camera_id < 0 || camera_id >= num_cams) return;
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_update_times[camera_id]);
    
    last_update_times[camera_id] = now;

    if (duration.count() > 0) {
        double current_fps = 1000.0 / duration.count();
        fps[camera_id] = (fps[camera_id] * 0.9) + (current_fps * 0.1);
    }

    cv::Mat processed_frame;
        if (frame.empty()) {
            processed_frame = cv::Mat::zeros(480, 640, CV_8UC3);
            cv::putText(processed_frame, "Camera " + std::to_string(camera_id) + ": Offline", cv::Point(300, 360), cv::FONT_HERSHEY_SIMPLEX, 2, cv::Scalar(0,0,255), 3);
        } else {
            cv::resize(frame, processed_frame, cv::Size(640, 480));
        }
    std::stringstream fps_ss;
    fps_ss << "FPS: " << std::fixed << std::setprecision(2) << fps[camera_id];
    cv::putText(processed_frame, fps_ss.str(), cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255,255,255), 2);
    // cv::cvtColor(processed_frame, processed_frame, cv::COLOR_BGR2RGB); // giữ BGR cho browser compatibility
    if (!processed_frame.empty()) {
        std::vector<int> compression_params = {cv::IMWRITE_JPEG_QUALITY, 70};
        std::lock_guard<std::mutex> lock(frame_mutexes[camera_id]);
        if (cv::imencode(".jpg", processed_frame, jpeg_buffers[camera_id], compression_params)) {
            frames_ready[camera_id] = true;
        } else {
            frames_ready[camera_id] = false;
            std::cerr << "Failed to encode frame for camera " << camera_id << std::endl;
        }
    }
}

void GstStreamer::killPort(int port) {
    std::string cmd = "echo orangepi | sudo kill -9 $(sudo lsof -t -i:" + std::to_string(port) + ")";
    int ret = system(cmd.c_str());
    if (ret == 0) {
        std::cout << "Đã kill port " << port << std::endl;
    } else {
        std::cout << "Không thể kill port hoặc port không bị chiếm!" << std::endl;
    }
}