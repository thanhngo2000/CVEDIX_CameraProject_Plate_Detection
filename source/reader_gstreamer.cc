// #include "reader_gstreamer.h"
// #include "logger.h"
// ReaderGStreamer::ReaderGStreamer() : pipeline(nullptr), source(nullptr), depay(nullptr), parse(nullptr), queue(nullptr), decoder(nullptr), sink(nullptr),
//                    frame_count(0), isOpened(false), use_hw_accel(false) {
//     gst_init(nullptr, nullptr);
// }

// ReaderGStreamer::~ReaderGStreamer() {
//     close();
// }

// void ReaderGStreamer::print_error(const char *msg, int err) {
//     // Reuse existing error printing, but adapt for GStreamer if needed
//     // For now, keep as is; GStreamer errors will be logged separately
//     char errbuf[128];
//     // Note: GStreamer doesn't use av_strerror; we'll handle errors in code
//     snprintf(errbuf, sizeof(errbuf), "GStreamer error code: %d", err);
//     Logger::error(std::string(msg) + ": " + std::string(errbuf));
// }

// int ReaderGStreamer::open(const std::string& input_url, bool use_hw) {
//     use_hw_accel = use_hw;

//     // Create pipeline and elements
//     pipeline = gst_pipeline_new("rtsp-h264-pipeline");
//     source = gst_element_factory_make("rtspsrc", "source");
//     depay = gst_element_factory_make("rtph264depay", "depay");
//     parse = gst_element_factory_make("h264parse", "parse");
//     queue = gst_element_factory_make("queue", "queue");
    
//     // Decoder selection based on use_hw
//     if (use_hw) {
//         decoder = gst_element_factory_make("mppvideodec", "decoder"); // Assuming mppvideodec is hardware
//         if (!decoder) {
//             Logger::warn("Hardware decoder mppvideodec not found, falling back to software.");
//             use_hw_accel = false;
//         } else {
//             Logger::info("Using hardware decoder: mppvideodec");
//         }
//     }
    
//     if (!use_hw_accel) {
//         decoder = gst_element_factory_make("avdec_h264", "decoder"); // Software fallback; adjust if needed
//         if (!decoder) {
//             Logger::error("No suitable decoder found");
//             close();
//             return -1;
//         }
//         Logger::info("Using software decoder: avdec_h264");
//     }
    
//     sink = gst_element_factory_make("appsink", "appsink");

//     if (!pipeline || !source || !depay || !parse || !queue || !decoder || !sink) {
//         Logger::error("Cannot create GStreamer elements");
//         close();
//         return -1;
//     }

//     // Configure elements
//     g_object_set(G_OBJECT(source), "location", input_url.c_str(), nullptr);
//     g_object_set(G_OBJECT(source), "latency", 200, nullptr); // Similar to max_delay
//     g_object_set(G_OBJECT(source), "protocols", 4, nullptr); // TCP only
//     g_object_set(G_OBJECT(parse), "config-interval", 1, nullptr);

//     GstCaps *caps = gst_caps_from_string("video/x-raw, format=NV12"); // Adjust for DMABuf if hw
//     if (use_hw_accel) {
//         gst_caps_append(gst_caps_from_string("memory:DMABuf"), caps);
//     }
//     gst_app_sink_set_caps(GST_APP_SINK(sink), caps);
//     gst_caps_unref(caps);

//     g_object_set(G_OBJECT(sink), "emit-signals", FALSE, // We'll pull manually in decodeFrame
//                  "sync", FALSE,
//                  "drop", FALSE,
//                  "max-buffers", 5, nullptr);

//     // Connect pad-added signal
//     g_signal_connect(source, "pad-added", G_CALLBACK(onPadAdded), depay);

//     // Add elements to pipeline
//     gst_bin_add_many(GST_BIN(pipeline), source, depay, parse, queue, decoder, sink, nullptr);

//     // Link static parts
//     if (!gst_element_link_many(depay, parse, queue, decoder, sink, nullptr)) {
//         Logger::error("Error linking pipeline elements");
//         close();
//         return -1;
//     }

//     // Start pipeline
//     if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
//         Logger::error("Failed to set pipeline to PLAYING");
//         close();
//         return -1;
//     }

//     // Get bus for error handling (we'll check in decodeFrame or separately)
//     bus = gst_element_get_bus(pipeline);

//     rtsp_url = input_url;
//     isOpened = true;
//     lastFrameTime = std::chrono::steady_clock::now();
//     last_fps_time = std::chrono::steady_clock::now();
//     Logger::info("ReaderGStreamer opened stream successfully from: " + rtsp_url);
//     return 0;
// }

// int ReaderGStreamer::decodeFrame(cv::Mat& outFrame) {
//     // Check for messages/errors on bus
//     GstMessage *msg = gst_bus_timed_pop_filtered(bus, 0, (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));
//     if (msg) {
//         if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
//             GError *err;
//             gchar *debug;
//             gst_message_parse_error(msg, &err, &debug);
//             Logger::error(std::string("GStreamer error: ") + err->message);
//             g_error_free(err);
//             g_free(debug);
//             gst_message_unref(msg);
//             close();
//             return -1;
//         } else if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) {
//             Logger::info("End of stream");
//             gst_message_unref(msg);
//             close();
//             return AVERROR_EOF; // Use similar error code
//         }
//         gst_message_unref(msg);
//     }

//     // Pull sample from appsink
//     GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
//     if (!sample) {
//         if (gst_app_sink_is_eos(GST_APP_SINK(sink))) {
//             close();
//             return AVERROR_EOF;
//         }
//         return -1; // No sample available
//     }

//     GstBuffer *buffer = gst_sample_get_buffer(sample);
//     if (!buffer) {
//         gst_sample_unref(sample);
//         return -1;
//     }

//     // Frame skipping logic
//     auto now = std::chrono::steady_clock::now();
//     auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastFrameTime).count();
//     if (elapsedMs < targetIntervalMs) {
//         gst_sample_unref(sample);
//         return 0; // Skipped
//     }
//     lastFrameTime = now;

//     // Get caps for width/height/format
//     int width = 0, height = 0;
//     GstCaps *caps = gst_sample_get_caps(sample);
//     if (caps) {
//         GstStructure *s = gst_caps_get_structure(caps, 0);
//         gst_structure_get_int(s, "width", &width);
//         gst_structure_get_int(s, "height", &height);
//     }

//     if (width <= 0 || height <= 0) {
//         gst_sample_unref(sample);
//         return -1;
//     }

//     // Handle buffer (DMABuf or CPU)
//     GstMapInfo info;
//     bool mapped = gst_buffer_map(buffer, &info, GST_MAP_READ);
//     if (!mapped) {
//         gst_sample_unref(sample);
//         return -1;
//     }

//     // Assuming NV12 format; convert to RGB for cv::Mat
//     // Similar to FFmpeg's sws_scale
//     cv::Mat nv12(height * 3 / 2, width, CV_8U, info.data);
//     outFrame = cv::Mat(height, width, CV_8UC3);
//     cv::cvtColor(nv12, outFrame, cv::COLOR_YUV2RGB_NV12);

//     gst_buffer_unmap(buffer, &info);
//     gst_sample_unref(sample);

//     // FPS logic (similar to sample)
//     frame_count++;
//     now = std::chrono::steady_clock::now();
//     if (std::chrono::duration_cast<std::chrono::seconds>(now - last_fps_time).count() >= 1) {
//         Logger::info("ReaderGStreamer FPS = " + std::to_string(frame_count));
//         frame_count = 0;
//         last_fps_time = now;
//     }

//     return 0;
// }

// void ReaderGStreamer::close() {
//     if (pipeline) {
//         gst_element_set_state(pipeline, GST_STATE_NULL);
//         gst_object_unref(pipeline);
//         pipeline = nullptr;
//     }
//     if (bus) {
//         gst_object_unref(bus);
//         bus = nullptr;
//     }
//     // No need to unref individual elements as they are owned by bin
//     source = nullptr;
//     depay = nullptr;
//     parse = nullptr;
//     queue = nullptr;
//     decoder = nullptr;
//     sink = nullptr;
//     isOpened = false;
// }

// // Static callback for pad-added (similar to sample)
// void ReaderGStreamer::onPadAdded(GstElement* src, GstPad* new_pad, gpointer data) {
//     GstElement* depay = static_cast<GstElement*>(data);
//     GstPad* sink_pad = gst_element_get_static_pad(depay, "sink");
//     if (gst_pad_is_linked(sink_pad)) {
//         gst_object_unref(sink_pad);
//         return;
//     }
//     if (gst_pad_link(new_pad, sink_pad) != GST_PAD_LINK_OK) {
//         Logger::error("Cannot link rtspsrc pad to depay");
//     } else {
//         Logger::info("RTSP pad linked successfully");
//     }
//     gst_object_unref(sink_pad);
// }