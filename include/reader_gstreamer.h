// #ifndef READER_GSTREAMER_H
// #define READER_GSTREAMER_H

// #include <iostream>
// #include <thread>
// #include <string>
// #include <chrono>
// #include <mutex>
// #include <opencv2/opencv.hpp>

// // #include "RgaUtils.h"
// // #include "im2d.hpp"
// #include "rga_helper.hpp"

// extern "C" {
// #include <gst/gst.h>
// #include <gst/app/gstappsink.h>
// }

// class ReaderGStreamer {
// public:
//     ReaderGStreamer();
//     ~ReaderGStreamer();
//     bool isOpened = false;
//     int open(const std::string& input_url, bool use_hw = false);
//     int decodeFrame(cv::Mat& frame);
//     void close();
//     static std::mutex decode_mutex;

// private:
//     void print_error(const char *msg, int err);

//     GstElement *pipeline;
//     GstElement *source;
//     GstElement *depay;
//     GstElement *parse;
//     GstElement *queue;
//     GstElement *decoder;
//     GstElement *sink;
//     GstBus *bus;
//     unsigned frame_count;
//     std::string rtsp_url; // store RTSP link
//     bool use_hw_accel;

//     std::chrono::steady_clock::time_point lastFrameTime;
//     std::chrono::steady_clock::time_point last_fps_time;
//     const int targetIntervalMs = 100;

//     static void onPadAdded(GstElement* src, GstPad* new_pad, gpointer data);
// };

// #endif // READER_H