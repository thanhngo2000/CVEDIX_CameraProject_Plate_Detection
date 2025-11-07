
#include "rga_helper.hpp"
#include "logger.h"

std::mutex rgaMutex;

int rga_resize(const cv::Mat &image, cv::Mat &resized_image) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    rga_buffer_t src;
    rga_buffer_t dst;
    im_rect src_rect;
    im_rect dst_rect;
    memset(&src, 0, sizeof(src));
    memset(&dst, 0, sizeof(dst));
    memset(&src_rect, 0, sizeof(src_rect));
    memset(&dst_rect, 0, sizeof(dst_rect));

    if (image.type() != CV_8UC3) {
        Logger::error("source image type is " + std::to_string(image.type()) + "!");
        return -1;
    }

    src = wrapbuffer_virtualaddr((void *)image.data, image.cols, image.rows, RK_FORMAT_RGB_888);
    dst = wrapbuffer_virtualaddr((void *)resized_image.data, resized_image.cols, resized_image.rows, RK_FORMAT_RGB_888);

    int ret = imcheck(src, dst, src_rect, dst_rect);
    if (IM_STATUS_NOERROR != ret) {
        Logger::error("rga check error! " + std::string(imStrError((IM_STATUS)ret)));
        releasebuffer_handle(src.handle);
        releasebuffer_handle(dst.handle);
        return -1;
    }

    IM_STATUS STATUS = imresize(src, dst);

    // release buffer
    releasebuffer_handle(src.handle);
    releasebuffer_handle(dst.handle);
    
    if (STATUS != IM_STATUS_SUCCESS) {
        Logger::error("imresize error: " + std::string(imStrError(STATUS)));
        return -1;
    }

    return 0;
}

int rga_nv12_to_rgb(AVFrame* src_frame, cv::Mat& dst_mat) {
    // std::lock_guard<std::mutex> lock(rgaMutex);
    rga_buffer_t src_img, dst_img;
    im_rect src_rect, dst_rect;
    rga_buffer_handle_t src_handle = 0, dst_handle = 0;
    int ret = 0;

    memset(&src_img, 0, sizeof(src_img));
    memset(&dst_img, 0, sizeof(dst_img));
    memset(&src_rect, 0, sizeof(src_rect));
    memset(&dst_rect, 0, sizeof(dst_rect));

    int src_width = src_frame->width, src_height = src_frame->height;
    if (src_width == 0 || src_height == 0 || src_frame->format != AV_PIX_FMT_NV12) {
        Logger::error("Invalid source image dimensions or format!");
        return -1;
    }
    int src_format = RK_FORMAT_YCbCr_420_SP;
    int src_buf_size = src_width * src_height * get_bpp_from_format(src_format);

    int dst_width = src_width, dst_height = src_height;
    int dst_format = RK_FORMAT_RGB_888;
    dst_mat.create(dst_height, dst_width, CV_8UC3);


    char* src_buf = nullptr;
    if (src_frame->linesize[0] != src_width || src_frame->linesize[1] != src_width) {
        src_buf = (char*)malloc(src_buf_size);
        if (!src_buf) {
            Logger::error("Failed to allocate source buffer!");
            return -1;
        }
        // Copy Y plane
        for (int i = 0; i < src_height; i++) {
            memcpy(src_buf + i * src_width, src_frame->data[0] + i * src_frame->linesize[0], src_width);
        }
        // Copy UV plane
        for (int i = 0; i < src_height / 2; i++) {
            memcpy(src_buf + src_width * src_height + i * src_width,
                   src_frame->data[1] + i * src_frame->linesize[1], src_width);
        }
    }

    // void* src_data = src_buf ? src_buf : (char*)src_frame->data[0];
    void* src_data = (char*)src_frame->data;
    src_img = wrapbuffer_virtualaddr(src_data, src_width, src_height, RK_FORMAT_YCbCr_420_SP);
    dst_img = wrapbuffer_virtualaddr(dst_mat.data, dst_width, dst_height, RK_FORMAT_RGB_888);

    // Set color space properties
    // imsetColorSpace(&src_img, IM_YUV_BT709_LIMIT_RANGE); // NV12 typically uses BT.601
    // imsetColorSpace(&dst_img, IM_RGB_FULL);              // RGB full range

    // Check RGA compatibility
    if (imcheck(src_img, dst_img, src_rect, dst_rect) != IM_STATUS_NOERROR) {
                Logger::error("rga check error: " + std::string(imStrError((IM_STATUS)ret)));
        return -1;
        releasebuffer_handle(src_img.handle);
        releasebuffer_handle(dst_img.handle);
        return -1;
    } else {
        // Perform color conversion
        IM_STATUS status = imcvtcolor(src_img, dst_img, RK_FORMAT_YCbCr_420_SP, RK_FORMAT_RGB_888);
        if (status != IM_STATUS_SUCCESS) {
            Logger::error("imcvtcolor error: " + std::string(imStrError(status)));
            releasebuffer_handle(src_img.handle);
            releasebuffer_handle(dst_img.handle);
            return -1;
        }
    }

    releasebuffer_handle(src_img.handle);
    releasebuffer_handle(dst_img.handle);
    if (src_buf)
        free(src_buf);

    return 0;
}

int rga_bgr_to_rgb(const cv::Mat& src, cv::Mat& dst) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    
    if (src.empty() || src.type() != CV_8UC3) {
        Logger::error("Invalid source image for BGR2RGB conversion");
        return -1;
    }
    
    dst.create(src.rows, src.cols, CV_8UC3);
    
    rga_buffer_t src_buf = wrapbuffer_virtualaddr((void*)src.data, src.cols, src.rows, RK_FORMAT_BGR_888);
    rga_buffer_t dst_buf = wrapbuffer_virtualaddr((void*)dst.data, dst.cols, dst.rows, RK_FORMAT_RGB_888);
    
    im_rect src_rect = {0, 0, src.cols, src.rows};
    im_rect dst_rect = {0, 0, src.cols, src.rows};
    
    int ret = imcheck(src_buf, dst_buf, src_rect, dst_rect);
    if (IM_STATUS_NOERROR != ret) {
        releasebuffer_handle(src_buf.handle);
        releasebuffer_handle(dst_buf.handle);
        return -1;
    }
    
    IM_STATUS status = imcvtcolor(src_buf, dst_buf, RK_FORMAT_BGR_888, RK_FORMAT_RGB_888);
    
    releasebuffer_handle(src_buf.handle);
    releasebuffer_handle(dst_buf.handle);
    
    if (status != IM_STATUS_SUCCESS) {
        Logger::error("RGA BGR2RGB conversion failed: " + std::string(imStrError(status)));
        return -1;
    }
    
    return 0;
}

int rga_crop(const cv::Mat& src, cv::Mat& dst, int x, int y, int w, int h) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    dst.create(h, w, src.type());
    rga_buffer_t src_buf = wrapbuffer_virtualaddr((void*)src.data, src.cols, src.rows, RK_FORMAT_RGB_888);
    rga_buffer_t dst_buf = wrapbuffer_virtualaddr((void*)dst.data, w, h, RK_FORMAT_RGB_888);
    im_rect src_rect = {x, y, w, h};
    im_rect dst_rect = {0, 0, w, h};
    if (imcheck(src_buf, dst_buf, src_rect, dst_rect) != IM_STATUS_NOERROR) {
        releasebuffer_handle(src_buf.handle);
        releasebuffer_handle(dst_buf.handle);
        return -1;
    }
    // imcrop chỉ nhận src_rect, các tham số sau là sync và release_fence_fd
    IM_STATUS status = imcrop(src_buf, dst_buf, src_rect, 1, nullptr);
    releasebuffer_handle(src_buf.handle);
    releasebuffer_handle(dst_buf.handle);
    return status == IM_STATUS_SUCCESS ? 0 : -1;
}

int rga_hconcat(const cv::Mat& left, const cv::Mat& right, cv::Mat& out) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    int rows = std::max(left.rows, right.rows);
    int cols = left.cols + right.cols;
    out.create(rows, cols, left.type());
    out.setTo(0);

    // Copy left
    rga_buffer_t left_buf = wrapbuffer_virtualaddr((void*)left.data, left.cols, left.rows, RK_FORMAT_RGB_888);
    rga_buffer_t out_buf = wrapbuffer_virtualaddr((void*)out.data, out.cols, out.rows, RK_FORMAT_RGB_888);
    im_rect left_rect = {0, 0, left.cols, left.rows};
    im_rect out_rect = {0, 0, left.cols, left.rows};
    // imcopy chỉ nhận sync và release_fence_fd, không nhận im_rect
    IM_STATUS status1 = imcopy(left_buf, out_buf, 1, nullptr);
    releasebuffer_handle(left_buf.handle);
    
    if (status1 != IM_STATUS_SUCCESS) {
        releasebuffer_handle(out_buf.handle);
        return -1;
    }

    // Copy right
    rga_buffer_t right_buf = wrapbuffer_virtualaddr((void*)right.data, right.cols, right.rows, RK_FORMAT_RGB_888);
    im_rect right_rect = {0, 0, right.cols, right.rows};
    im_rect out_rect2 = {left.cols, 0, right.cols, right.rows};
    IM_STATUS status2 = imcopy(right_buf, out_buf, 1, nullptr);
    releasebuffer_handle(right_buf.handle);
    releasebuffer_handle(out_buf.handle);
    
    return status2 == IM_STATUS_SUCCESS ? 0 : -1;
}

int rga_rectangle(cv::Mat& img, int x, int y, int w, int h, const cv::Scalar& color) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    // Tạo một ảnh nhỏ màu solid
    cv::Mat rect_img(h, w, img.type(), color);
    return rga_blend(rect_img, img, x, y);
}

int rga_blend(const cv::Mat& src, cv::Mat& dst, int x, int y) {
    std::lock_guard<std::mutex> lock(rgaMutex);
    rga_buffer_t src_buf = wrapbuffer_virtualaddr((void*)src.data, src.cols, src.rows, RK_FORMAT_RGB_888);
    rga_buffer_t dst_buf = wrapbuffer_virtualaddr((void*)dst.data, dst.cols, dst.rows, RK_FORMAT_RGB_888);
    im_rect src_rect = {0, 0, src.cols, src.rows};
    im_rect dst_rect = {x, y, src.cols, src.rows};
    // imblend chỉ nhận mode, sync, release_fence_fd
    IM_STATUS status = imblend(src_buf, dst_buf, IM_ALPHA_BLEND_SRC_OVER, 1, nullptr);
    releasebuffer_handle(src_buf.handle);
    releasebuffer_handle(dst_buf.handle);
    return status == IM_STATUS_SUCCESS ? 0 : -1;
}

