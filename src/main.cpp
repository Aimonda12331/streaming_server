#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <memory>
#include <signal.h>
#include <atomic>
#include "gst_reader.h"
#include "gst_streamer.h"

// Global flag để dừng chương trình
std::atomic<bool> g_running{true};
std::vector<std::unique_ptr<GstReader>> g_readers;
std::vector<std::thread> g_threads;
std::unique_ptr<GstStreamer> g_web_streamer;

// Signal handler cho Ctrl+C
void signalHandler(int signal) {
    static bool handling = false;
    if (handling) return;
    handling = true;
    
    std::cout << "\n[INFO] Nhận signal " << signal << " - Đang dừng chương trình..." << std::endl;
    g_running.store(false);
    
    // Dừng web streamer trước
    if (g_web_streamer) {
        g_web_streamer->stopWebServer();
    }
    
    // Dừng các pipeline trước
    for (auto& reader : g_readers) {
        if (reader) {
            reader->stop();
        }
    }

    // Kill tất cả tiến trình streaming_server khi Ctrl+C
    system("echo orangepi | sudo -S killall -9 streaming_server");
    exit(0); //luôn thoát tiến trình
}

int main(int argc, char *argv[]){
    // Đăng ký signal handler
    signal(SIGINT, signalHandler);  // Ctrl+C
    signal(SIGTERM, signalHandler); // Terminate signal
    
    std::cout << "[INFO] Khởi tạo GStreamer..." << std::endl;
    gst_init(&argc, &argv); // Khởi tạo GStreamer

    // Danh sách các URL RTSP
    std::vector<std::string> rtsp_urls = {
    // "rtsp://103.147.186.175:18554/AA06E7CPAJCD058",
    "rtsp://103.147.186.175:18554/AA06E7CPAJ91031",
    "rtsp://103.147.186.175:18554/9L02DA3PAJ39B2F"
    //     // Thêm các link RTSP khác ở đây
    };


    // Khởi tạo web streamer
    g_web_streamer = std::make_unique<GstStreamer>(rtsp_urls.size());
    g_web_streamer->killPort(8080);
    g_web_streamer->startWebServer(8080);

    std::cout << "[INFO] Khởi tạo " << rtsp_urls.size() << " camera threads..." << std::endl;
    for (int i = 0; i < rtsp_urls.size(); ++i) {
        std::string name = "Camera " + std::to_string(i) + " (" + rtsp_urls[i] + ")";
        
        // Tạo GstReader
        g_readers.emplace_back(std::make_unique<GstReader>(name));
        
        // Kết nối với web streamer
        g_readers[i]->setWebStreamer(g_web_streamer.get(), i);
        
        // Tạo thread để chạy pipeline RTSP
        g_threads.emplace_back([i, &rtsp_urls]() {
            std::cout << "[INFO] Bắt đầu pipeline cho Camera " << i << std::endl;
            g_readers[i]->rtsp_init(rtsp_urls[i]);
            std::cout << "[INFO] Pipeline Camera " << i << " đã kết thúc" << std::endl;
        });
    }

    std::cout << "\n=== Multi-Camera RTSP Console Reader ===" << std::endl;
    std::cout << "Cameras: " << rtsp_urls.size() << std::endl;
    std::cout << "Web Stream: http://localhost:8080" << std::endl;
    std::cout << "Console application running..." << std::endl;
    std::cout << "Press Ctrl+C to stop..." << std::endl;

    // Chờ cho đến khi bị dừng
    while (g_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Cleanup
    std::cout << "[INFO] Cleaning up..." << std::endl;
    
    // Dừng web streamer
    if (g_web_streamer) {
        g_web_streamer->stopWebServer();
    }
    
    // Dừng các pipeline
    for (auto& reader : g_readers) {
        if (reader) {
            reader->stop();
        }
    }
    
    // Đợi threads kết thúc
    for (auto& t : g_threads) {
        if (t.joinable()) {
            t.join();
        }
    }
    


    // Clear vectors
    g_readers.clear();
    g_threads.clear();
    g_web_streamer.reset();

    std::cout << "[INFO] Chương trình đã dừng hoàn toàn." << std::endl;
    return 0;
}