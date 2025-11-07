#pragma once
#include <mutex>
#include <opencv2/opencv.hpp>

extern "C" {
#include <dev/ffmpeg/libavformat/avformat.h>
#include <dev/ffmpeg/libavcodec/avcodec.h>
#include <dev/ffmpeg/libavutil/opt.h>
#include <dev/ffmpeg/libavutil/error.h>
#include <dev/ffmpeg/libavutil/imgutils.h>
#include <dev/ffmpeg/libavutil/hwcontext.h>
#include <dev/ffmpeg/libswscale/swscale.h>
}

#include "im2d.h"
#include "rga.h"
#include "RgaUtils.h"
#include "dma_alloc.h"

#define DMA_HEAP_DMA32_UNCACHED_PATH "/dev/dma_heap/system-uncached-dma32"

static std::mutex dma_mutex;

int rga_resize(const cv::Mat &image, cv::Mat &resized_image);
int rga_nv12_to_rgb(AVFrame* src_frame, cv::Mat& dst_mat);
int rga_bgr_to_rgb(const cv::Mat& src, cv::Mat& dst);
// Crop: giống như cv::Mat roi = img(rect)
int rga_crop(const cv::Mat& src, cv::Mat& dst, int x, int y, int w, int h);

// Ghép ảnh ngang: giống như cv::hconcat
int rga_hconcat(const cv::Mat& left, const cv::Mat& right, cv::Mat& out);

// Overlay/vẽ hình chữ nhật (rectangle)
int rga_rectangle(cv::Mat& img, int x, int y, int w, int h, const cv::Scalar& color);

// Overlay/vẽ ảnh (blend)
int rga_blend(const cv::Mat& src, cv::Mat& dst, int x, int y);