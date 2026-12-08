// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * What Pixels::Render() puts on the wire, checked byte for byte against a captured
 * transmission. The RMT calls are stubbed here rather than in stubs.cpp because this test
 * has to keep the frame the driver handed over - the shared stub throws it away.
 */
#include <driver/rmt_tx.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>

#include "Arduino.h"
#include "Pixels.h"
#include "PixelsError.h"

static uint8_t captured[512];
static size_t captured_size = 0;
// Set to have the peripheral still busy with the previous frame, or refuse the next one.
static bool previous_frame_pending = false;
static bool frame_refused = false;

esp_err_t rmt_new_tx_channel(rmt_tx_channel_config_t const*, rmt_channel_handle_t* h) {
  *h = reinterpret_cast<rmt_channel_handle_t>(1);
  return ESP_OK;
}
esp_err_t rmt_new_bytes_encoder(rmt_bytes_encoder_config_t const*, rmt_encoder_handle_t* h) {
  *h = reinterpret_cast<rmt_encoder_handle_t>(1);
  return ESP_OK;
}
esp_err_t rmt_enable(rmt_channel_handle_t) { return ESP_OK; }
esp_err_t rmt_del_channel(rmt_channel_handle_t) { return ESP_OK; }
esp_err_t rmt_tx_wait_all_done(rmt_channel_handle_t, int) {
  return previous_frame_pending ? ESP_FAIL : ESP_OK;
}
esp_err_t rmt_transmit(rmt_channel_handle_t, rmt_encoder_handle_t, void const* d, size_t n,
                       rmt_transmit_config_t const*) {
  if (frame_refused) {
    return ESP_FAIL;
  }
  captured_size = n;
  memcpy(captured, d, n);
  return ESP_OK;
}

/*
 * One case, because its first step is the one before Init(), and the strip is a singleton that
 * stays set up once it is.
 */
TEST(FrameTest, PutsWhatIsDrawnOnTheWire) {
  Pixels& p = Pixels::GetInstance();
  EXPECT_TRUE(p.Render() == PixelsError::kNotInitialised && p.IsDirty())
      << "before Init() there is no channel, and the frame stays owed";
  p.Init(10);

  p.ClearPixels();
  p.SetPixel(0u, 10u, 20u, 30u);  // Red=10, Green=20, Blue=30
  p.SetPixel(12u, 1u, 2u, 3u);    // row 1, column 1 -> byte offset 36
  p.Render();

  EXPECT_EQ(captured_size, 330u) << "frame is 110 * 3 bytes";
  EXPECT_TRUE(captured[0] == 20u && captured[1] == 10u && captured[2] == 30u)
      << "pixel 0 goes out as green, red, blue";
  EXPECT_TRUE(captured[36] == 2u && captured[37] == 1u && captured[38] == 3u)
      << "pixel 12 goes out as green, red, blue at offset 36";
  EXPECT_FALSE(p.IsDirty()) << "render clears the dirty flag";

  captured_size = 0;
  p.Render();
  EXPECT_EQ(captured_size, 0u) << "an unchanged frame is not retransmitted";

  p.DisablePixels();
  p.Render();
  bool all_dark = true;
  for (size_t i = 0; i < captured_size; i++) {
    if (captured[i] != 0u) all_dark = false;
  }
  EXPECT_TRUE(all_dark) << "disablePixels blanks the frame";

  p.EnablePixels();
  p.Render();
  EXPECT_TRUE(captured[0] == 20u && captured[1] == 10u && captured[2] == 30u)
      << "enablePixels restores it without a redraw";

  p.SetPixel(0u, 1u, 1u, 1u);
  previous_frame_pending = true;
  EXPECT_TRUE(p.Render() == PixelsError::kBusy && !p.IsDirty())
      << "a previous frame that does not finish keeps this one off the wire";
  previous_frame_pending = false;

  p.SetPixel(0u, 2u, 2u, 2u);
  frame_refused = true;
  EXPECT_TRUE(p.Render() == PixelsError::kNotSent && !p.IsDirty())
      << "and a frame the driver refuses";
  frame_refused = false;
}
