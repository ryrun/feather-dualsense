package main

import (
	"encoding/binary"
	"testing"
)

func TestParsePayloadVersion3Timing(t *testing.T) {
	payload := make([]byte, payloadLength)
	payload[0] = 3
	payload[1] = 2
	binary.LittleEndian.PutUint16(payload[2:4], 77)
	binary.LittleEndian.PutUint16(payload[42:44], 1001)
	binary.LittleEndian.PutUint16(payload[44:46], 1510)
	binary.LittleEndian.PutUint16(payload[46:48], 83)
	binary.LittleEndian.PutUint16(payload[48:50], 999)
	binary.LittleEndian.PutUint16(payload[50:52], 2002)
	binary.LittleEndian.PutUint16(payload[52:54], 412)
	binary.LittleEndian.PutUint16(payload[54:56], 1408)
	binary.LittleEndian.PutUint16(payload[56:58], 1000)
	payload[58] = 3
	payload[59] = 4
	payload[60] = 5
	payload[61] = 6
	payload[62] = 7

	report := parsePayload(payload)
	if report.Version != 3 || report.ControllerType != 2 || report.Sequence != 77 {
		t.Fatalf("unexpected report header: %+v", report)
	}
	want := timingInfo{
		InputIntervalLast:          1001,
		InputIntervalMax:           1510,
		CallbackMax:                83,
		OutputIntervalLast:         999,
		OutputIntervalMax:          2002,
		InputToOutputLast:          412,
		InputToOutputMax:           1408,
		OutputReportsPerSecond:     1000,
		InputLateCount:             3,
		OutputQueueBusyCount:       4,
		OutputTransferFailureCount: 5,
		InvalidInputCount:          6,
		StatusBusyCount:            7,
	}
	if report.Timing != want {
		t.Fatalf("unexpected timing payload: got %+v, want %+v", report.Timing, want)
	}
}

func TestStatusPayloadWithReportID(t *testing.T) {
	packet := make([]byte, packetLength)
	packet[0] = reportID
	packet[1] = 3

	payload, ok := statusPayload(packet)
	if !ok {
		t.Fatal("packet with status report ID was rejected")
	}
	if len(payload) != payloadLength || payload[0] != 3 {
		t.Fatalf("unexpected payload: len=%d version=%d", len(payload), payload[0])
	}
}
