#include "camera.h"

#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "bsp/esp32_p4_eye.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_video_device.h"
#include "linux/videodev2.h"

#define CAMERA_VIDEO_BUFFERS     2
#define CAMERA_WARMUP_FRAMES     8

static const char *TAG = "camera";

static uint16_t interpolate_rgb565(uint16_t top_left, uint16_t top_right,
                                   uint16_t bottom_left, uint16_t bottom_right,
                                   uint32_t x_weight, uint32_t y_weight)
{
    const uint32_t x_inv = 65536U - x_weight;
    const uint32_t y_inv = 65536U - y_weight;

    const uint32_t r_top = (((top_left >> 11) & 0x1FU) * x_inv +
                            ((top_right >> 11) & 0x1FU) * x_weight) >> 16;
    const uint32_t r_bottom = (((bottom_left >> 11) & 0x1FU) * x_inv +
                               ((bottom_right >> 11) & 0x1FU) * x_weight) >> 16;
    const uint32_t r = (r_top * y_inv + r_bottom * y_weight) >> 16;

    const uint32_t g_top = (((top_left >> 5) & 0x3FU) * x_inv +
                            ((top_right >> 5) & 0x3FU) * x_weight) >> 16;
    const uint32_t g_bottom = (((bottom_left >> 5) & 0x3FU) * x_inv +
                               ((bottom_right >> 5) & 0x3FU) * x_weight) >> 16;
    const uint32_t g = (g_top * y_inv + g_bottom * y_weight) >> 16;

    const uint32_t b_top = ( (top_left & 0x1FU) * x_inv +
                             (top_right & 0x1FU) * x_weight) >> 16;
    const uint32_t b_bottom = ((bottom_left & 0x1FU) * x_inv +
                               (bottom_right & 0x1FU) * x_weight) >> 16;
    const uint32_t b = (b_top * y_inv + b_bottom * y_weight) >> 16;

    return (uint16_t)((r << 11) | (g << 5) | b);
}

esp_err_t camera_init(void)
{
    esp_err_t ret = bsp_camera_start(NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize camera through BSP: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Camera initialized through BSP");
    return ESP_OK;
}

esp_err_t camera_capture_rgb565(uint16_t *destination, size_t width, size_t height)
{
    if (destination == NULL || width == 0 || height == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int video_fd = open(BSP_CAMERA_DEVICE, O_RDWR);
    if (video_fd < 0) {
        ESP_LOGE(TAG, "Failed to open %s", BSP_CAMERA_DEVICE);
        return ESP_FAIL;
    }

    esp_err_t ret = ESP_FAIL;
    uint8_t *video_buffers[CAMERA_VIDEO_BUFFERS] = {0};
    size_t video_buffer_sizes[CAMERA_VIDEO_BUFFERS] = {0};
    bool streaming = false;
    uint32_t source_width = 0;
    uint32_t source_height = 0;
    uint32_t source_stride = 0;

    struct v4l2_format format = {0};
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    format.fmt.pix.width = 1920;
    format.fmt.pix.height = 1080;
    format.fmt.pix.pixelformat = V4L2_PIX_FMT_RGB565;
    format.fmt.pix.field = V4L2_FIELD_NONE;

    if (ioctl(video_fd, VIDIOC_S_FMT, &format) != 0) {
        ESP_LOGE(TAG, "Failed to set camera format");
        goto cleanup;
    }

    source_width = format.fmt.pix.width;
    source_height = format.fmt.pix.height;
    source_stride = format.fmt.pix.bytesperline;
    if (source_stride < source_width * sizeof(uint16_t)) {
        source_stride = source_width * sizeof(uint16_t);
    }

    ESP_LOGI(TAG, "Capture format: %ux%u, stride=%u",
             (unsigned)source_width, (unsigned)source_height, (unsigned)source_stride);

    struct v4l2_requestbuffers request = {
        .count = CAMERA_VIDEO_BUFFERS,
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .memory = V4L2_MEMORY_USERPTR,
    };
    if (ioctl(video_fd, VIDIOC_REQBUFS, &request) != 0) {
        ESP_LOGE(TAG, "Failed to request camera buffers");
        goto cleanup;
    }

    for (int i = 0; i < CAMERA_VIDEO_BUFFERS; ++i) {
        struct v4l2_buffer buffer = {
            .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
            .memory = V4L2_MEMORY_USERPTR,
            .index = i,
        };
        if (ioctl(video_fd, VIDIOC_QUERYBUF, &buffer) != 0) {
            ESP_LOGE(TAG, "Failed to query camera buffer %d", i);
            goto cleanup;
        }

        video_buffer_sizes[i] = buffer.length;
        video_buffers[i] = heap_caps_malloc(
            video_buffer_sizes[i], MALLOC_CAP_SPIRAM | MALLOC_CAP_CACHE_ALIGNED);
        if (video_buffers[i] == NULL) {
            ESP_LOGE(TAG, "Failed to allocate camera buffer %d", i);
            ret = ESP_ERR_NO_MEM;
            goto cleanup;
        }

        buffer.m.userptr = (unsigned long)video_buffers[i];
        if (ioctl(video_fd, VIDIOC_QBUF, &buffer) != 0) {
            ESP_LOGE(TAG, "Failed to queue camera buffer %d", i);
            goto cleanup;
        }
    }

    enum v4l2_buf_type buffer_type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(video_fd, VIDIOC_STREAMON, &buffer_type) != 0) {
        ESP_LOGE(TAG, "Failed to start camera stream");
        goto cleanup;
    }
    streaming = true;

    const size_t required_bytes = (size_t)source_stride * source_height;
    const uint32_t crop_size = source_width < source_height ? source_width : source_height;
    const uint32_t crop_left = (source_width - crop_size) / 2;
    const uint32_t crop_top = (source_height - crop_size) / 2;

    for (int frame_number = 0; frame_number < CAMERA_WARMUP_FRAMES; ++frame_number) {
        struct v4l2_buffer buffer = {
            .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
            .memory = V4L2_MEMORY_USERPTR,
        };
        if (ioctl(video_fd, VIDIOC_DQBUF, &buffer) != 0) {
            ESP_LOGE(TAG, "Failed to acquire camera frame");
            goto cleanup;
        }

        if (buffer.index >= CAMERA_VIDEO_BUFFERS || buffer.bytesused < required_bytes) {
            ESP_LOGE(TAG, "Camera frame is smaller than expected");
            goto cleanup;
        }

        if (frame_number == CAMERA_WARMUP_FRAMES - 1) {
            const uint8_t *source = video_buffers[buffer.index];

            for (size_t y = 0; y < height; ++y) {
                const uint32_t source_y_fp = (uint32_t)(((uint64_t)y * crop_size << 16) / height);
                const uint32_t source_y = source_y_fp >> 16;
                const uint32_t next_y = source_y + 1 < crop_size ? source_y + 1 : source_y;
                const uint32_t y_weight = source_y_fp & 0xFFFFU;
                const uint16_t *top_line = (const uint16_t *)(source +
                    (crop_top + source_y) * source_stride);
                const uint16_t *bottom_line = (const uint16_t *)(source +
                    (crop_top + next_y) * source_stride);

                for (size_t x = 0; x < width; ++x) {
                    const uint32_t source_x_fp = (uint32_t)(((uint64_t)x * crop_size << 16) / width);
                    const uint32_t source_x = source_x_fp >> 16;
                    const uint32_t next_x = source_x + 1 < crop_size ? source_x + 1 : source_x;
                    const uint32_t x_weight = source_x_fp & 0xFFFFU;

                    destination[y * width + x] = interpolate_rgb565(
                        top_line[crop_left + source_x],
                        top_line[crop_left + next_x],
                        bottom_line[crop_left + source_x],
                        bottom_line[crop_left + next_x],
                        x_weight, y_weight);
                }
            }
        }

        buffer.m.userptr = (unsigned long)video_buffers[buffer.index];
        buffer.length = video_buffer_sizes[buffer.index];
        if (ioctl(video_fd, VIDIOC_QBUF, &buffer) != 0) {
            ESP_LOGW(TAG, "Failed to requeue camera buffer");
            goto cleanup;
        }
    }

    ESP_LOGI(TAG, "Captured %ux%u frame after %d warm-up frames",
             (unsigned)source_width, (unsigned)source_height, CAMERA_WARMUP_FRAMES);
    ret = ESP_OK;

cleanup:
    if (streaming) {
        ioctl(video_fd, VIDIOC_STREAMOFF, &buffer_type);
    }
    for (int i = 0; i < CAMERA_VIDEO_BUFFERS; ++i) {
        heap_caps_free(video_buffers[i]);
    }
    close(video_fd);
    return ret;
}
