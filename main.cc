#include <opencv2/opencv.hpp>
#include <iostream>
#include <string>
#include <chrono>
#include <thread>
#include <atomic>
#include <vector>
#include <yaml-cpp/yaml.h>

// #include "manager.h"

#include "detector.h"
#include "logger.h"
#include "rknnPool.hpp"
#include "stream.h"
#include "osd.h" 
#include "server.h"
#include "message.h"
#include "watchdog.h"
#include "reader_gstreamer.h"
#include "track.h"

// choose reader implementation
// #define USE_GSTREAMER_READER
#define USE_FFMPEG_READER

#if defined(USE_GSTREAMER_READER)
#include "reader_gstreamer.h"
#else
#include "reader.h"
#endif

#if defined(USE_GSTREAMER_READER)
// using ReaderType = ReaderGStreamer;
#else
using ReaderType = Reader;
#endif


void producer(ReaderType& reader, rknnPool<Detector, FrameWithMetadata, DetectionWithMetadata>& pool, std::atomic<bool>& done, int reader_id, Watchdog& watchdog) {
    std::string component_id = "producer_" + std::to_string(reader_id);
    
    while (!done) {
        // Send heartbeat to watchdog
        watchdog.heartbeat(component_id);
        
        cv::Mat frame;
        if (reader.decodeFrame(frame) != 0) {
            Logger::info("Producer " + std::to_string(reader_id) + " stream ended or error.");
            break; 
        }
        if (frame.empty()) {
            continue;
        }
        auto capture_time = std::chrono::system_clock::now();
        FrameWithMetadata frame_data(std::move(frame), capture_time, reader_id);
        pool.put(std::move(frame_data));
    }
    Logger::info("Producer " + std::to_string(reader_id) + " finished.");
}

void consumer(rknnPool<Detector, FrameWithMetadata, DetectionWithMetadata>& pool, std::vector<Tracking>& trackers, Stream& stream, OSD& osd, Server& server, Message& message_client, std::atomic<bool>& done, Watchdog& watchdog) {
    std::string component_id = "consumer";
    
    while (!done) {
        // Send heartbeat to watchdog
        watchdog.heartbeat(component_id);
        
        DetectionWithMetadata result;
        if (pool.get(result) == 0) {
            int camera_id = result.camera_id;
            
            // Ensure we have a tracker for this camera
            if (camera_id >= 0 && camera_id < static_cast<int>(trackers.size())) {
                trackers[camera_id].run(result.original_frame, result.detections);
                std::vector<cv::Rect> plates = trackers[camera_id].getPlates();
                
                for (const auto& plate : plates) {
                    cv::Rect img_rect(0, 0, result.original_frame.cols, result.original_frame.rows);
                    cv::Rect valid_plate = plate & img_rect;
                    if (valid_plate.width > 0 && valid_plate.height > 0) {
                        cv::Mat plate_img = result.original_frame(valid_plate);
                        message_client.sendMessage(result.capture_time, result.camera_id, plate_img);
                    }
                }
                
                trackers[camera_id].draw_tracks(result.original_frame);
                stream.updateFrame(result.original_frame, camera_id);
                
                auto current_time = std::chrono::system_clock::now();   
                std::chrono::duration<double, std::milli> latency = current_time - result.capture_time;
                Logger::info("Latency for camera " + std::to_string(result.camera_id) + ": " + std::to_string(latency.count()) + " ms");
            } else {
                Logger::warn("Invalid camera_id: " + std::to_string(camera_id));
            }

            if (cv::waitKey(1) >= 0) {
                done.store(true);
                break;
            }

        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if (done) break;
        }
    }
    Logger::info("Consumer finished.");
}

void handle_input(std::atomic<bool>& done) {
    Logger::info("Press Enter to stop...");
    std::string line;
    std::getline(std::cin, line);
    done.store(true);
}

std::vector<std::string> loadCameraUrls(const std::string &yamlPath)
{
    std::vector<std::string> urls;
    try
    {
        YAML::Node config = YAML::LoadFile(yamlPath);
        if (config["cameras"])
        {
            for (const auto &cam : config["cameras"])
            {
                urls.push_back(cam.as<std::string>());
            }
        }
        else
        {
            Logger::error("Cannot find 'cameras' in file YAML: " + yamlPath);
        }
    }
    catch (const std::exception &e)
    {
        Logger::error("Error when reading " + yamlPath + ": " + e.what());
    }
    return urls;
}

int main() {
    // Initialize logger
    Logger::setAllLevels();

    // Load camera URLs from configs/camera.yaml (copied into build by CMake)
    auto cameraUrls = loadCameraUrls("configs/camera.yaml");
    if (cameraUrls.empty()) {
        Logger::error("No camera URLs loaded from configs/camera.yaml");
        return -1;
    }

    // Khởi tạo động các Reader, chỉ giữ lại các Reader mở thành công
    std::vector<std::unique_ptr<ReaderType>> readers;
    std::vector<std::string> openedCameraUrls;
    std::vector<int> cameraIndices; // mapping index for trackers/stream
    int camIdx = 0;
    for (const auto& url : cameraUrls) {
    auto reader = std::make_unique<ReaderType>();
        if (reader->open(url, true) == 0) {
            readers.push_back(std::move(reader));
            openedCameraUrls.push_back(url);
            cameraIndices.push_back(camIdx);
            Logger::info("Successfully opened camera " + std::to_string(camIdx) + ": " + url);
        } else {
            Logger::error("Failed to open camera " + std::to_string(camIdx) + ": " + url);
        }
        camIdx++;
    }
    int numCameras = readers.size();
    if (numCameras == 0) {
        Logger::error("No RTSP streams could be opened.");
        return -1;
    }
    Logger::info("Number of RTSP streams opened: " + std::to_string(numCameras));

    // Initialize Watchdog
    Watchdog watchdog(10.0);

    // Register producer watchdog for camera
    for (int i = 0; i < numCameras; i++) {
        watchdog.registerComponent("producer_" + std::to_string(i), [i]() {
            Logger::error("Producer " + std::to_string(i) + " timeout - attempting restart");
            
        });
    }

    watchdog.registerComponent("consumer", []() {
        Logger::error("Consumer timeout - system may be overloaded");
    });

    // Start watchdog
    watchdog.start();

    std::string model_path = "../model/yolo11n_quantization_no_postprocessing.rknn";

    int threadNum = 4;
    rknnPool<Detector, FrameWithMetadata, DetectionWithMetadata> pool(model_path, threadNum);
    if (pool.init() != 0) {
        Logger::error("Failed to initialize rknnPool.");
        return -1;
    }
    Logger::info("rknnPool initialized successfully with " + std::to_string(threadNum) + " threads.");

    std::vector<Tracking> trackers(numCameras);

    Stream stream;
    stream.setMaxCameras(numCameras);
    stream.startWebServer(8080);

    OSD osd;

    Message message_client("tcp://localhost:1883", "rockchip_3566");
    message_client.connect();

    Server server;

    std::atomic<bool> done(false);

    std::thread input_thread(handle_input, std::ref(done));

    // Tạo producer threads tương ứng với số camera thực tế
    std::vector<std::thread> producer_threads;
    for (int i = 0; i < numCameras; i++) {
        producer_threads.emplace_back(producer, std::ref(*readers[i]), std::ref(pool), std::ref(done), i, std::ref(watchdog));
    }

    // Create single consumer thread that handles all cameras
    std::thread consumer_thread(consumer, std::ref(pool), std::ref(trackers), std::ref(stream), std::ref(osd), std::ref(server), std::ref(message_client), std::ref(done), std::ref(watchdog));

    // Wait for all producer threads to finish
    for (auto& thread : producer_threads) {
        thread.join();
    }

    consumer_thread.join();
    input_thread.join();

    // Stop watchdog before cleanup
    watchdog.stop();

    // Close all readers
    for (auto& reader : readers) {
        reader->close();
    }

    stream.stopWebServer();
    message_client.disconnect();
    server.close();
    osd.release();
    return 0;
}
