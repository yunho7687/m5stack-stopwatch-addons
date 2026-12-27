/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

// TinyUSB build options for all apps: full speed, one microphone, one serial port and one small read-only drive. An app
// uses those that are in its configuration. The chip has five endpoints towards the computer, the control endpoint
// included: microphone 1, drive 1, serial port 2.
#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU is set by the tinyusb component
#endif

#define CFG_TUSB_OS            OPT_OS_FREERTOS
#define CFG_TUSB_DEBUG         0
#define CFG_TUSB_RHPORT0_MODE  (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_ENABLED        1
#define CFG_TUD_ENDPOINT0_SIZE 64

#define CFG_TUD_AUDIO 1
#define CFG_TUD_CDC   1
#define CFG_TUD_MSC   1
#define CFG_TUD_HID   0

#define CFG_TUD_MSC_EP_BUFSIZE 512
#define CFG_TUD_CDC_RX_BUFSIZE 512
#define CFG_TUD_CDC_TX_BUFSIZE 64

// 48 kHz, mono, 16 bits: 48 samples per 1 ms frame, and one more when the audio clock runs fast.
#define USB_MIC_SAMPLE_RATE  48000
#define USB_MIC_PACKET_BYTES ((USB_MIC_SAMPLE_RATE / 1000 + 1) * 2)

#define CFG_TUD_AUDIO_ENABLE_EP_IN           1
#define CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL     1
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX    USB_MIC_PACKET_BYTES
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ 2048
