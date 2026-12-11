#ifndef VIDEO_OUTPUT_H
#define VIDEO_OUTPUT_H

#include "pico_hdmi/hstx_packet.h"

#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Video Output Configuration
// ============================================================================

// Video mode selection (define VIDEO_MODE_320x240 or VIDEO_MODE_1280x720 before including this header)
#ifdef VIDEO_MODE_320x240

// 1280x240 @ 60Hz - True 240p (Quad Clock Rate)
// Pixel Clock: 25.2 MHz (15kHz scan rate)
// H_TOTAL = 1600 pixels, V_TOTAL = 262 lines
// Active: 1280 (320x4), Front: 32 (8x4), Sync: 192 (48x4), Back: 96 (24x4)
#define MODE_H_FRONT_PORCH 32
#define MODE_H_SYNC_WIDTH 192
#define MODE_H_BACK_PORCH 96
#define MODE_H_ACTIVE_PIXELS 1280

#define MODE_V_FRONT_PORCH 4
#define MODE_V_SYNC_WIDTH 4
#define MODE_V_BACK_PORCH 14
#define MODE_V_ACTIVE_LINES 240

// HSTX clock divider: clk_sys / 1 = 126 MHz -> 25.2 MHz pixel clock (with CSR_CLKDIV=5)
#define MODE_HSTX_CLK_DIV 2
#define MODE_HSTX_CSR_CLKDIV 5

#elif defined(VIDEO_MODE_1280x720)

// 1280x720 @ 60Hz (CEA VIC 4)
// Pixel clock: 74.25 MHz (using sys_clk=372 MHz gives 74.4 MHz, within HDMI tolerance)
// Sync polarity: both H and V are POSITIVE (unlike VIC 1's negative)
#define MODE_H_FRONT_PORCH 110
#define MODE_H_SYNC_WIDTH 40
#define MODE_H_BACK_PORCH 220
#define MODE_H_ACTIVE_PIXELS 1280

#define MODE_V_FRONT_PORCH 5
#define MODE_V_SYNC_WIDTH 5
#define MODE_V_BACK_PORCH 20
#define MODE_V_ACTIVE_LINES 720

// HSTX clock: sys_clk / 1 = 372 MHz -> 74.4 MHz pixel clock (with CSR_CLKDIV=5)
#define MODE_HSTX_CLK_DIV 2
#define MODE_HSTX_CSR_CLKDIV 5

// 720p60 uses positive sync polarity on both H and V
#define MODE_SYNC_POSITIVE 1

#else

// 640x480 @ 60Hz (VIC 1) - Default mode
// Pixel clock: 25.2 MHz
#ifdef MODE_640_BP_DI
// Back-porch data-island variant: front porch trades 8px to the back porch
// (16/48 -> 8/56) so preamble+DI+video preamble+guard (54px) fits in the
// back porch and DI_IN_HSYNC below selects 0. Total (800) and pixel clock
// are unchanged; active area and sync width are CEA. Some strict sinks
// appear to reject data islands overlapping the hsync pulse (640x480-bpdi).
#define MODE_H_FRONT_PORCH 8
#define MODE_H_SYNC_WIDTH 96
#define MODE_H_BACK_PORCH 56
#else
#define MODE_H_FRONT_PORCH 16
#define MODE_H_SYNC_WIDTH 96
#define MODE_H_BACK_PORCH 48
#endif
#define MODE_H_ACTIVE_PIXELS 640

#define MODE_V_FRONT_PORCH 10
#define MODE_V_SYNC_WIDTH 2
#define MODE_V_BACK_PORCH 33
#define MODE_V_ACTIVE_LINES 480

// HSTX clock divider: 1 (no division)
#define MODE_HSTX_CLK_DIV 2
#define MODE_HSTX_CSR_CLKDIV 5

#endif

#define MODE_H_TOTAL_PIXELS (MODE_H_FRONT_PORCH + MODE_H_SYNC_WIDTH + MODE_H_BACK_PORCH + MODE_H_ACTIVE_PIXELS)
#define MODE_V_TOTAL_LINES (MODE_V_FRONT_PORCH + MODE_V_SYNC_WIDTH + MODE_V_BACK_PORCH + MODE_V_ACTIVE_LINES)

// Data Island placement:
// Prefer back porch for DI (more sink-tolerant), but only if it fits with the
// required video preamble+guard band in active lines. Fall back to hsync pulse
// when hsync is wide enough (e.g. 640x480).
#define W_VIDEO_PREAMBLE 8
#define W_VIDEO_GUARD_BAND 2
#if (MODE_H_BACK_PORCH >= (W_PREAMBLE + W_DATA_ISLAND + W_VIDEO_PREAMBLE + W_VIDEO_GUARD_BAND))
#define DI_IN_HSYNC 0
#define DI_HSYNC_ACTIVE false
#elif (MODE_H_SYNC_WIDTH >= (W_PREAMBLE + W_DATA_ISLAND))
#define DI_IN_HSYNC 1
#define DI_HSYNC_ACTIVE true
#define SYNC_AFTER_DI (MODE_H_SYNC_WIDTH - W_PREAMBLE - W_DATA_ISLAND)
#else
#define DI_IN_HSYNC 0
#define DI_HSYNC_ACTIVE false
#endif

// Frame dimensions (set via video_output_init)
extern uint16_t frame_width;
extern uint16_t frame_height;

// ============================================================================
// Global State
// ============================================================================

extern volatile uint32_t video_frame_count;

// ============================================================================
// Public Interface
// ============================================================================

typedef void (*video_output_task_fn)(void);
typedef void (*video_output_vsync_cb_t)(void);

/**
 * Scanline Callback:
 * Called by the video output system when it needs pixel data for a scanline.
 *
 * @param v_scanline The current vertical scanline (0 to MODE_V_TOTAL_LINES - 1)
 * @param active_line The current active video line (0 to MODE_V_ACTIVE_LINES - 1),
 *                    only valid if active_video is true.
 * @param line_buffer Buffer to fill with MODE_H_ACTIVE_PIXELS RGB565 pixels (packed as uint32_t pairs).
 *                    The buffer MUST be filled with (MODE_H_ACTIVE_PIXELS / 2) uint32_t words.
 *                    - 640x480 mode: 640 pixels = 320 uint32_t words
 *                    - 320x240 mode: 1280 pixels = 640 uint32_t words (4x pixel repetition)
 */
typedef void (*video_output_scanline_cb_t)(uint32_t v_scanline, uint32_t active_line, uint32_t *line_buffer);

/**
 * Initialize HSTX and DMA for video output.
 * @param width Framebuffer width in pixels (e.g., 320)
 * @param height Framebuffer height in pixels (e.g., 240)
 */
void video_output_init(uint16_t width, uint16_t height);

/**
 * Register the scanline callback.
 */
void video_output_set_scanline_callback(video_output_scanline_cb_t cb);

/**
 * Register a VSYNC callback, called once per frame at the start of vertical sync.
 */
void video_output_set_vsync_callback(video_output_vsync_cb_t cb);

/**
 * Register a background task to run in the Core 1 loop.
 * This is typically used for audio processing.
 */
void video_output_set_background_task(video_output_task_fn task);

/**
 * Get DVI mode status.
 * @return true if DVI mode (no HDMI audio), false if HDMI mode
 */
bool video_output_get_dvi_mode(void);

/**
 * Set DVI mode.
 * When enabled, disables all HDMI Data Islands (no audio output).
 * Some monitors have trouble syncing with HDMI Data Islands.
 * Default: false (HDMI mode with audio).
 * @param enabled true for DVI mode, false for HDMI mode with audio
 */
void video_output_set_dvi_mode(bool enabled);

// Clean pause/resume of HSTX+DMA output for flash writes from the other core.
// Pause takes effect in the core1 loop (DMA aborted, HSTX disabled, DMA IRQ
// masked); resume resyncs output from frame start. Avoids DMA state desync
// that a bare multicore lockout causes mid-line.
void video_output_pause_for_flash(void);
bool video_output_flash_paused(void);
void video_output_resume_from_flash(void);

/**
 * Core 1 entry point for video output.
 * This function does not return.
 */
void video_output_core1_run(void);

/**
 * Reconfigure HDMI audio for a different sample rate.
 * Updates ACR, Audio InfoFrame, and packet timing.
 * Can be called after video_output_init() to override the default 48kHz.
 * @param sample_rate Audio sample rate in Hz (e.g. 32000, 44100, 48000)
 */
void pico_hdmi_set_audio_sample_rate(uint32_t sample_rate);

#endif // VIDEO_OUTPUT_H
