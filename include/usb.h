/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ring.h"
#include "regs.h"
#include "host_data.h"
constexpr uint32_t USB_PMA_BASE = 0x40006C00;	/* packet memory */
constexpr uint32_t USB_BTABLE_COUNT_RX = 6;
constexpr uint32_t USB_COUNT_MASK = 0x3FF;
constexpr uint32_t USB_MIDI_PACKET_SIZE = 4;	/* cable and code index, then three MIDI bytes */
constexpr uint32_t USB_CIN_SYSEX_END_1 = 5;	/* also single-byte system common */
constexpr uint32_t USB_CIN_SYSEX_END_2 = 6;
constexpr uint32_t USB_CIN_SINGLE_BYTE = 15;
constexpr uint32_t SYSEX_IN_BUF_SIZE = 12288;

/* The USB device descriptor of the descriptor object. */
struct UsbDeviceDescriptor {
	uint8_t length, type;
	uint16_t usb_version;
	uint8_t device_class, subclass, protocol, max_packet;
	uint16_t vendor_id, product_id, device_version;
	uint8_t manufacturer, product, serial, configurations;
};

/* ASCII string at +4 as a UTF-16 string descriptor (usb_ascii_string_desc_vtable). */
class UsbAsciiStringDescriptor : public mcu::USB_Descriptor {
public:
	const char *text;
	uint16_t onGetLength() override LABEL(usb_string_desc_length);
	uint8_t onGetData(int index) override LABEL(usb_string_desc_byte_at);
};

/* USB MIDI bulk IN endpoint (the transmit object, board + CTX_USB_MIDI): a ring of 4-byte event
   packets at +24, +48 set while an endpoint write is outstanding. */
class UsbMidiTx : public mcu::USB_Endpoint {
public:
	RingQueue queue;
	uint8_t busy;
	void onReset() override LABEL(usb_midi_in_open);
	void onTransmissionComplete() override LABEL(usb_midi_in_tx_done);
};

/* USB MIDI bulk OUT endpoint (the receive object): a byte triplet queue of received messages at +24, then
   the SysEx message being collected. */
class UsbMidiRx : public mcu::USB_Endpoint {
public:
	ByteTripletQueue queue;
	uint16_t sysex_length;				/* unused: 1.11's layout */
	uint8_t sysex_buffer[SYSEX_IN_BUF_SIZE];	/* the SysEx queue (features/usb_midi_in.cpp) */
	uint8_t sysex_active;
	uint32_t sysex_index;				/* unused: 1.11's layout */
	void onReset() override LABEL(usb_midi_out_open);
	void onReceptionComplete() override LABEL(usb_midi_rx_packets);
};

/* Descriptors held as their bytes after the vtable. */
class UsbDeviceDescriptorObject : public mcu::USB_Descriptor {
public:
	uint16_t onGetLength() override LABEL(widget_get_byte4);
	uint8_t onGetData(int index) override LABEL(widget_item_byte_copy);
	UsbDeviceDescriptor desc;	/* +4 */
};

constexpr uint32_t USB_CONFIG_DESCRIPTOR_SIZE = 101;

class UsbConfigDescriptorObject : public mcu::USB_Descriptor {
public:
	uint16_t onGetLength() override LABEL(widget_get_halfword6);
	uint8_t onGetData(int index) override LABEL(widget_item_byte);
	uint8_t bytes[USB_CONFIG_DESCRIPTOR_SIZE];	/* +4: configuration, interfaces, MIDI streaming, endpoints */
};

class UsbLangidDescriptor : public mcu::USB_Descriptor {
public:
	uint16_t onGetLength() override LABEL(widget_get_byte4_copy);
	uint8_t onGetData(int index) override LABEL(widget_item_byte_copy2);
	uint8_t bytes[4];		/* +4 */
};

/* The USB MIDI device (board + CTX_USB_MIDI_RX): the receive queue and the transmit object, then the
   descriptor objects usbd_descriptor_slot_ptr hands to endpoint 0, then the receive endpoint. */
struct UsbMidiDevice {
	UsbMidiDevice();
	ByteTripletQueue *rx_queue;		/* +0 */
	UsbMidiTx *tx;				/* +4 */
	UsbDeviceDescriptorObject device;	/* +8 */
	UsbConfigDescriptorObject config;	/* +32 */
	UsbLangidDescriptor langid;		/* +140 */
	UsbAsciiStringDescriptor manufacturer;	/* +148 */
	UsbAsciiStringDescriptor product;	/* +156 */
	UsbAsciiStringDescriptor serial;	/* +164 */
	UsbMidiRx rx;				/* +172 */
};

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static_assert(__builtin_offsetof(UsbMidiDevice, langid) == 140, "UsbMidiDevice");
static_assert(__builtin_offsetof(UsbMidiDevice, rx) == 172, "UsbMidiDevice");
#pragma GCC diagnostic pop
extern UsbMidiDevice usb_midi_device;
void usb_midi_send_short(UsbMidiTx *tx, uint32_t message) LABEL(usb_midi_send_short);

/* Sends one SysEx message {u16 length, bytes} as USB-MIDI event packets (usb_midi_sysex_out.cpp). */
void usb_midi_send_sysex(UsbMidiTx *tx, uint16_t *message) LABEL(usb_midi_send_sysex);
