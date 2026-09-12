package main

import (
	"encoding/binary"
	"runtime"
	"testing"
	"time"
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

func TestHubKeepsLatestReportWhenSubscriberIsFull(t *testing.T) {
	h := newHub()
	ch := h.add()
	defer h.remove(ch)
	for i := byte(0); i < 20; i++ {
		h.publish([]byte{i})
	}
	for want := byte(12); want < 20; want++ {
		select {
		case message := <-ch:
			if len(message) != 1 || message[0] != want {
				t.Fatalf("got %v, want report %d", message, want)
			}
		default:
			t.Fatalf("missing report %d", want)
		}
	}
}

func TestHubPublishWithConcurrentReceiver(t *testing.T) {
	previous := runtime.GOMAXPROCS(4)
	defer runtime.GOMAXPROCS(previous)
	h := newHub()
	ch := h.add()
	stop := make(chan struct{})
	defer close(stop)
	go func() {
		for {
			select {
			case <-ch:
			case <-stop:
				return
			}
		}
	}()
	done := make(chan struct{})
	go func() {
		for i := 0; i < 200000; i++ {
			h.publish([]byte{1})
		}
		close(done)
	}()
	select {
	case <-done:
	case <-time.After(10 * time.Second):
		t.Fatal("publisher blocked while the subscriber was draining reports")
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
