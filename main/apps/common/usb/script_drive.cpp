/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "script_drive.h"
#include <script_drive_image.h>
#include <tusb.h>
#include <algorithm>
#include <atomic>
#include <cstring>

namespace {

constexpr uint8_t SenseMediumNotPresent = 0x3A;

std::atomic_bool ejected{false};

}  // namespace

void usb::insertScriptDrive()
{
    ejected = false;
}

extern "C" {

void tud_msc_inquiry_cb(uint8_t, uint8_t vendor[8], uint8_t product[16], uint8_t revision[4])
{
    std::memcpy(vendor, "M5Stack ", 8);
    std::memcpy(product, "StopWatch       ", 16);
    std::memcpy(revision, "1.0 ", 4);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    if (ejected) tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, SenseMediumNotPresent, 0);
    return !ejected;
}

void tud_msc_capacity_cb(uint8_t, uint32_t* count, uint16_t* size)
{
    *count = stopwatch_assets::DriveSectors;
    *size  = stopwatch_assets::DriveSectorSize;
}

bool tud_msc_start_stop_cb(uint8_t, uint8_t, bool start, bool load_eject)
{
    if (load_eject) ejected = !start;
    return true;
}

int32_t tud_msc_read10_cb(uint8_t, uint32_t sector, uint32_t offset, void* buffer, uint32_t size)
{
    using stopwatch_assets::DriveImage;
    if (sector >= stopwatch_assets::DriveSectors) return TUD_MSC_RET_ERROR;
    const std::size_t from =
        std::min<std::size_t>(sector * stopwatch_assets::DriveSectorSize + offset, sizeof(DriveImage));
    const std::size_t count = std::min<std::size_t>(size, sizeof(DriveImage) - from);
    std::memcpy(buffer, DriveImage + from, count);
    std::memset(static_cast<uint8_t*>(buffer) + count, 0, size - count);
    return size;
}

bool tud_msc_is_writable_cb(uint8_t)
{
    return false;
}

int32_t tud_msc_write10_cb(uint8_t, uint32_t, uint32_t, uint8_t*, uint32_t)
{
    return TUD_MSC_RET_ERROR;
}

int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t*, void*, uint16_t)
{
    constexpr uint8_t InvalidCommand = 0x20;
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, InvalidCommand, 0);
    return TUD_MSC_RET_ERROR;
}

}  // extern "C"
