#pragma once

#include <stdint.h>
#include "build_config.h"

namespace status_hid {

constexpr uint8_t kReportId = 0x7e;
constexpr uint8_t kReportVersion = 3;
constexpr uint16_t kVendorUsagePage = 0xff42;
constexpr uint8_t kReportSize = 63;
constexpr uint8_t kPacketSize = 64;
constexpr uint8_t kVendorUsagePageLow = kVendorUsagePage & 0xff;
constexpr uint8_t kVendorUsagePageHigh = kVendorUsagePage >> 8;

static_assert(FEATHER_STATUS_HID_RATE_HZ > 0,
              "FEATHER_STATUS_HID_RATE_HZ must be greater than zero");

enum class ControllerType : uint8_t {
  kUnknown = 0,
  kDualSense = 1,
  kDualSenseEdge = 2,
};

enum Flags : uint16_t {
  kFlagControllerConnected = 1u << 0,
  kFlagTouch0Active = 1u << 1,
  kFlagTouch1Active = 1u << 2,
  kFlagGyroMouseActive = 1u << 3,
  kFlagGyroStickActive = 1u << 4,
  kFlagTimedOutputMouse = 1u << 5,
  kFlagTimedOutputGamepad = 1u << 6,
  kFlagInputTimeout = 1u << 7,
  kFlagOutputStalled = 1u << 8,
  kFlagSequenceStart = 1u << 9,
};

struct TouchPoint {
  bool active;
  uint8_t id;
  uint16_t x;
  uint16_t y;
};

struct Report {
  uint8_t version;
  uint8_t controller_type;
  uint16_t sequence;
  uint64_t buttons;
  uint8_t left_x;
  uint8_t left_y;
  uint8_t right_x;
  uint8_t right_y;
  uint8_t l2;
  uint8_t r2;
  uint16_t flags;
  uint8_t touch0_id;
  uint8_t touch1_id;
  uint16_t touch0_x;
  uint16_t touch0_y;
  uint16_t touch1_x;
  uint16_t touch1_y;
  int16_t gyro_x;
  int16_t gyro_y;
  int16_t gyro_z;
  int16_t accel_x;
  int16_t accel_y;
  int16_t accel_z;
  uint16_t input_interval_last_us;
  uint16_t input_interval_max_us;
  uint16_t callback_duration_max_us;
  uint16_t output_interval_last_us;
  uint16_t output_interval_max_us;
  uint16_t input_to_output_last_us;
  uint16_t input_to_output_max_us;
  uint16_t output_reports_per_second;
  uint8_t input_late_count;
  uint8_t output_queue_busy_count;
  uint8_t output_transfer_failure_count;
  uint8_t invalid_input_count;
  uint8_t status_send_busy_count;
} __attribute__((packed));

static_assert(sizeof(Report) == kReportSize,
              "Status HID payload must fit in one 64-byte packet with report ID");
static_assert(sizeof(Report) + 1 == kPacketSize,
              "Status HID report ID plus payload must be one 64-byte packet");

#if FEATHER_STATUS_HID_ENABLE
void Init();
void Task();
void SetConnected(ControllerType type);
void SetDisconnected();
void InputTimedOut();
void ResetDeviceOutput();
void UpdateFromInput(uint8_t const* report, uint16_t len, uint64_t buttons,
                     const TouchPoint& touch0, const TouchPoint& touch1,
                     bool gyro_mouse_active, bool gyro_stick_active,
                     bool timed_output_is_mouse);
void RecordTiming(uint32_t callback_start_us, uint32_t callback_end_us);
void RecordInvalidInput();
void RecordOutputQueueBusy();
void RecordOutputQueued(uint32_t source_input_us);
void RecordOutputComplete(uint32_t completed_us);
void RecordOutputTransferFailure();
#else
inline void Init() {}
inline void Task() {}
inline void SetConnected(ControllerType) {}
inline void SetDisconnected() {}
inline void InputTimedOut() {}
inline void ResetDeviceOutput() {}
inline void UpdateFromInput(uint8_t const*, uint16_t, uint64_t,
                            const TouchPoint&, const TouchPoint&, bool, bool,
                            bool) {}
inline void RecordTiming(uint32_t, uint32_t) {}
inline void RecordInvalidInput() {}
inline void RecordOutputQueueBusy() {}
inline void RecordOutputQueued(uint32_t) {}
inline void RecordOutputComplete(uint32_t) {}
inline void RecordOutputTransferFailure() {}
#endif

}  // namespace status_hid
