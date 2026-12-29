#include "status_hid.h"

#if FEATHER_STATUS_HID_ENABLE

#include <string.h>

#include "device_out.h"
#include "pico/stdlib.h"

namespace status_hid {
namespace {

constexpr uint32_t kReportIntervalUs = 1000000u / FEATHER_STATUS_HID_RATE_HZ;
constexpr uint32_t kOutputRateWindowUs = 1000000u;
constexpr uint16_t kLateInputThresholdUs = 1500;

Report g_report = {};
bool g_sequence_start = true;
uint32_t g_last_send_us = 0;
uint32_t g_last_input_us = 0;
uint16_t g_interval_last_us = 0;
uint16_t g_interval_max_us = 0;
uint16_t g_callback_max_us = 0;
uint32_t g_last_output_complete_us = 0;
uint32_t g_queued_source_input_us = 0;
uint32_t g_output_queued_us = 0;
bool g_output_pending = false;
uint16_t g_output_interval_last_us = 0;
uint16_t g_output_interval_max_us = 0;
uint16_t g_input_to_output_last_us = 0;
uint16_t g_input_to_output_max_us = 0;
uint32_t g_output_rate_window_start_us = 0;
uint16_t g_output_rate_window_count = 0;
uint16_t g_output_reports_per_second = 0;
uint8_t g_input_late_count = 0;
uint8_t g_output_queue_busy_count = 0;
uint8_t g_output_transfer_failure_count = 0;
uint8_t g_invalid_input_count = 0;
uint8_t g_status_send_busy_count = 0;

int16_t ReadLe16(uint8_t const* data) {
  return static_cast<int16_t>(static_cast<uint16_t>(data[0]) |
                              (static_cast<uint16_t>(data[1]) << 8));
}

uint16_t ClampU16(uint32_t value) {
  return value > 0xffffu ? 0xffffu : static_cast<uint16_t>(value);
}

void IncrementSaturating(uint8_t* value) {
  if (*value != 0xffu) {
    ++*value;
  }
}

void ResetPayload() {
  memset(&g_report, 0, sizeof(g_report));
  g_report.version = kReportVersion;
  g_report.left_x = g_report.left_y = g_report.right_x = g_report.right_y = 128;
}

void ResetTimingWindow() {
  g_interval_max_us = 0;
  g_callback_max_us = 0;
  g_output_interval_max_us = 0;
  g_input_to_output_max_us = 0;
  g_input_late_count = 0;
  g_output_queue_busy_count = 0;
  g_output_transfer_failure_count = 0;
  g_invalid_input_count = 0;
  g_status_send_busy_count = 0;
}

void ResetOutputTiming(uint32_t now) {
  g_output_pending = false;
  g_last_output_complete_us = 0;
  g_queued_source_input_us = 0;
  g_output_interval_last_us = 0;
  g_input_to_output_last_us = 0;
  g_output_rate_window_start_us = now;
  g_output_rate_window_count = 0;
  g_output_reports_per_second = 0;
}

void UpdateOutputRate(uint32_t now) {
  const uint32_t elapsed = now - g_output_rate_window_start_us;
  if (elapsed < kOutputRateWindowUs) {
    return;
  }

  const uint32_t rate =
      (static_cast<uint32_t>(g_output_rate_window_count) * 1000000u +
       elapsed / 2u) /
      elapsed;
  g_output_reports_per_second = ClampU16(rate);
  g_output_rate_window_count = 0;
  g_output_rate_window_start_us = now;
}

}  // namespace

void Init() {
  ResetPayload();
  ResetOutputTiming(time_us_32());
}

void Task() {
  const uint32_t now = time_us_32();
  UpdateOutputRate(now);
  if (static_cast<uint32_t>(now - g_last_send_us) < kReportIntervalUs) {
    return;
  }

  if (!device_out::StatusReady()) {
    IncrementSaturating(&g_status_send_busy_count);
    return;
  }
  Report report = g_report;
  // Only a new stream, not the normal 16-bit wrap, resets gap tracking.
  if (g_sequence_start) {
    report.flags |= kFlagSequenceStart;
  }
  // A missing completion cannot be observed by the failure callback alone.
  if (g_output_pending && now - g_output_queued_us >= 5000u) {
    report.flags |= kFlagOutputStalled;
  }
  report.sequence = static_cast<uint16_t>(report.sequence + 1);
  report.input_interval_last_us = g_interval_last_us;
  report.input_interval_max_us = g_interval_max_us;
  report.callback_duration_max_us = g_callback_max_us;
  report.output_interval_last_us = g_output_interval_last_us;
  report.output_interval_max_us = g_output_interval_max_us;
  report.input_to_output_last_us = g_input_to_output_last_us;
  report.input_to_output_max_us = g_input_to_output_max_us;
  report.output_reports_per_second = g_output_reports_per_second;
  report.input_late_count = g_input_late_count;
  report.output_queue_busy_count = g_output_queue_busy_count;
  report.output_transfer_failure_count = g_output_transfer_failure_count;
  report.invalid_input_count = g_invalid_input_count;
  report.status_send_busy_count = g_status_send_busy_count;
  if (device_out::QueueStatus(reinterpret_cast<uint8_t const*>(&report),
                              sizeof(report))) {
    g_sequence_start = false;
    g_report.sequence = report.sequence;
    g_last_send_us = now;
    ResetTimingWindow();
  } else {
    IncrementSaturating(&g_status_send_busy_count);
  }
}

void SetConnected(ControllerType type) {
  const uint32_t now = time_us_32();
  ResetPayload();
  g_sequence_start = true;
  g_last_input_us = 0;
  g_interval_last_us = 0;
  ResetTimingWindow();
  ResetOutputTiming(now);
  g_report.controller_type = static_cast<uint8_t>(type);
  g_report.flags = kFlagControllerConnected;
}

void SetDisconnected() {
  const uint32_t now = time_us_32();
  ResetPayload();
  g_sequence_start = true;
  g_last_input_us = 0;
  g_interval_last_us = 0;
  ResetTimingWindow();
  ResetOutputTiming(now);
}

void ResetDeviceOutput() {
  ResetOutputTiming(time_us_32());
  g_output_interval_max_us = 0;
  g_input_to_output_max_us = 0;
}

void InputTimedOut() {
  // Keep the connection, sequence and timing counters across input loss.
  const uint16_t sequence = g_report.sequence;
  const uint8_t type = g_report.controller_type;
  const uint16_t flags = g_report.flags & (kFlagTimedOutputMouse | kFlagTimedOutputGamepad);
  ResetPayload();
  g_report.sequence = sequence;
  g_report.controller_type = type;
  g_report.flags = flags | kFlagControllerConnected | kFlagInputTimeout;
}

void UpdateFromInput(uint8_t const* report, uint16_t len, uint64_t buttons,
                     const TouchPoint& touch0, const TouchPoint& touch1,
                     bool gyro_mouse_active, bool gyro_stick_active,
                     bool timed_output_is_mouse) {
  if (len == 0) {
    return;
  }

  g_report.buttons = buttons;

  const uint8_t report_base = (report[0] == 0x01) ? 1 : 0;
  if (len >= static_cast<uint16_t>(report_base + 6)) {
    g_report.left_x = report[report_base + 0];
    g_report.left_y = report[report_base + 1];
    g_report.right_x = report[report_base + 2];
    g_report.right_y = report[report_base + 3];
    g_report.l2 = report[report_base + 4];
    g_report.r2 = report[report_base + 5];
  }

  uint16_t flags = kFlagControllerConnected;
  if (touch0.active) {
    flags |= kFlagTouch0Active;
  }
  if (touch1.active) {
    flags |= kFlagTouch1Active;
  }
  if (gyro_mouse_active) {
    flags |= kFlagGyroMouseActive;
  }
  if (gyro_stick_active) {
    flags |= kFlagGyroStickActive;
  }
  flags |= timed_output_is_mouse ? kFlagTimedOutputMouse
                                 : kFlagTimedOutputGamepad;
  g_report.flags = flags;

  g_report.touch0_id = touch0.id;
  g_report.touch1_id = touch1.id;
  g_report.touch0_x = touch0.x;
  g_report.touch0_y = touch0.y;
  g_report.touch1_x = touch1.x;
  g_report.touch1_y = touch1.y;

  constexpr uint8_t kGyroOffset = 15;
  constexpr uint8_t kAccelOffset = 21;
  constexpr uint8_t kGyroZ = kGyroOffset + 4;
  constexpr uint8_t kAccelZ = kAccelOffset + 4;
  if (len > report_base + kGyroZ + 1) {
    g_report.gyro_x = ReadLe16(&report[report_base + kGyroOffset + 0]);
    g_report.gyro_y = ReadLe16(&report[report_base + kGyroOffset + 2]);
    g_report.gyro_z = ReadLe16(&report[report_base + kGyroOffset + 4]);
  }
  if (len > report_base + kAccelZ + 1) {
    g_report.accel_x = ReadLe16(&report[report_base + kAccelOffset + 0]);
    g_report.accel_y = ReadLe16(&report[report_base + kAccelOffset + 2]);
    g_report.accel_z = ReadLe16(&report[report_base + kAccelOffset + 4]);
  }
}

void RecordTiming(uint32_t callback_start_us, uint32_t callback_end_us) {
  if (g_last_input_us != 0) {
    const uint16_t interval =
        ClampU16(static_cast<uint32_t>(callback_start_us - g_last_input_us));
    g_interval_last_us = interval;
    if (interval > g_interval_max_us) {
      g_interval_max_us = interval;
    }
    if (interval > kLateInputThresholdUs) {
      IncrementSaturating(&g_input_late_count);
    }
  }
  g_last_input_us = callback_start_us;

  const uint16_t duration =
      ClampU16(static_cast<uint32_t>(callback_end_us - callback_start_us));
  if (duration > g_callback_max_us) {
    g_callback_max_us = duration;
  }
}

void RecordInvalidInput() {
  IncrementSaturating(&g_invalid_input_count);
}

void RecordOutputQueueBusy() {
  IncrementSaturating(&g_output_queue_busy_count);
}

void RecordOutputQueued(uint32_t source_input_us) {
  g_output_pending = true;
  g_output_queued_us = time_us_32();
  g_queued_source_input_us = source_input_us;
}

void RecordOutputComplete(uint32_t completed_us) {
  g_output_pending = false;
  if (g_last_output_complete_us != 0) {
    const uint16_t interval =
        ClampU16(static_cast<uint32_t>(completed_us - g_last_output_complete_us));
    g_output_interval_last_us = interval;
    if (interval > g_output_interval_max_us) {
      g_output_interval_max_us = interval;
    }
  }
  g_last_output_complete_us = completed_us;

  if (g_queued_source_input_us != 0) {
    const uint16_t latency = ClampU16(
        static_cast<uint32_t>(completed_us - g_queued_source_input_us));
    g_input_to_output_last_us = latency;
    if (latency > g_input_to_output_max_us) {
      g_input_to_output_max_us = latency;
    }
  }
  g_queued_source_input_us = 0;

  if (g_output_rate_window_count != 0xffffu) {
    ++g_output_rate_window_count;
  }
}

void RecordOutputTransferFailure() {
  g_output_pending = false;
  g_queued_source_input_us = 0;
  IncrementSaturating(&g_output_transfer_failure_count);
}

}  // namespace status_hid

#endif  // FEATHER_STATUS_HID_ENABLE
