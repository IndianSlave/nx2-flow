// SPDX-License-Identifier: GPL-2.0-or-later

// The console's USB port made an MTP device (mtp.h): usb:ds with an interface of the still-image class (6/1/1, PTP's, which
// computers look at for MTP), a bulk endpoint each way and an interrupt one for events, at full, high and super speed, as libnx's
// own USB code sets a device up. The responder runs on a thread of its own; each transfer waits on its endpoint's completion, a
// tenth of a second at a time, so that Stop is heard.

#include "mtp.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace Mtp {

#ifdef __SWITCH__
namespace {

constexpr std::size_t kBuffer = 1 << 20;  // (one transfer: page-aligned, as the USB's DMA takes it)

std::atomic<bool> g_running{false};
volatile bool g_stop = false;
std::thread g_thread;
std::mutex g_mutex;
Stats g_stats;
std::string g_last_error;
UsbDsInterface* g_interface;
Responder* g_responder;  // (the one answering now, for what it is doing: under g_mutex)
UsbDsEndpoint *g_in, *g_out, *g_event;

bool Transfer(UsbDsEndpoint* ep, void* buf, std::size_t size, u32* done) {
    u32 urb = 0;
    if (R_FAILED(usbDsEndpoint_PostBufferAsync(ep, buf, size, &urb))) return false;
    while (true) {
        if (R_SUCCEEDED(eventWait(&ep->CompletionEvent, 100000000ull))) break;
        if (g_stop) {
            usbDsEndpoint_Cancel(ep);
            eventWait(&ep->CompletionEvent, 1000000000ull);
            eventClear(&ep->CompletionEvent);
            return false;
        }
    }
    eventClear(&ep->CompletionEvent);
    UsbDsReportData report;
    u32 requested = 0;
    if (R_FAILED(usbDsEndpoint_GetReportData(ep, &report)) || R_FAILED(usbDsParseReportData(&report, urb, &requested, done))) return false;
    return true;
}

struct Usb : Transport {
    u8* buf = static_cast<u8*>(aligned_alloc(0x1000, kBuffer));
    ~Usb() override { std::free(buf); }
    long Read(void* to, std::size_t size) override {
        if (!buf) return -1;
        // (waiting for the computer while the cable isn't there, or the host hasn't set the device up yet)
        while (!g_stop) {
            UsbState state = UsbState_Detached;
            if (R_SUCCEEDED(usbDsGetState(&state)) && state == UsbState_Configured) break;
            svcSleepThread(100000000ull);
        }
        if (g_stop) return -1;
        u32 done = 0;
        if (!Transfer(g_out, buf, std::min(size, kBuffer), &done)) return g_stop ? -1 : 0;
        std::memcpy(to, buf, done);
        return done;
    }
    bool Write(const void* from, std::size_t size, bool end) override {
        if (!buf) return false;
        const u8* p = static_cast<const u8*>(from);
        while (size) {
            const std::size_t n = std::min(size, kBuffer);
            std::memcpy(buf, p, n);
            u32 done = 0;
            if (!Transfer(g_in, buf, n, &done) || done != n) return false;
            p += n, size -= n;
        }
        (void)end;  // (the endpoint ends a transfer of a whole number of packets with a zero-length one: zlt)
        return true;
    }
};

Result Setup() {
    Result rc = usbDsInitialize();
    if (R_FAILED(rc)) return rc;
    static const u16 kLangs[] = {0x0409};
    u8 manufacturer = 0, product = 0, serial = 0;
    rc = usbDsAddUsbLanguageStringDescriptor(nullptr, kLangs, 1);
    if (R_SUCCEEDED(rc)) rc = usbDsAddUsbStringDescriptor(&manufacturer, "Nintendo");
    if (R_SUCCEEDED(rc)) rc = usbDsAddUsbStringDescriptor(&product, "Nintendo Switch 2 (nx2-flow)");
    if (R_SUCCEEDED(rc)) rc = usbDsAddUsbStringDescriptor(&serial, "nx2-flow");
    struct usb_device_descriptor device = {
        .bLength = USB_DT_DEVICE_SIZE, .bDescriptorType = USB_DT_DEVICE, .bcdUSB = 0x0110, .bDeviceClass = 0, .bDeviceSubClass = 0,
        .bDeviceProtocol = 0, .bMaxPacketSize0 = 0x40, .idVendor = 0x057e, .idProduct = 0x3000, .bcdDevice = 0x0100,
        .iManufacturer = manufacturer, .iProduct = product, .iSerialNumber = serial, .bNumConfigurations = 1,
    };
    if (R_SUCCEEDED(rc)) rc = usbDsSetUsbDeviceDescriptor(UsbDeviceSpeed_Full, &device);
    device.bcdUSB = 0x0200;
    if (R_SUCCEEDED(rc)) rc = usbDsSetUsbDeviceDescriptor(UsbDeviceSpeed_High, &device);
    device.bcdUSB = 0x0300, device.bMaxPacketSize0 = 0x09;
    if (R_SUCCEEDED(rc)) rc = usbDsSetUsbDeviceDescriptor(UsbDeviceSpeed_Super, &device);
    static const u8 kBos[] = {0x05, 0x0F, 0x16, 0x00, 0x02, 0x07, 0x10, 0x02, 0x02, 0x00, 0x00, 0x00,
                              0x0A, 0x10, 0x03, 0x00, 0x0E, 0x00, 0x03, 0x00, 0x00, 0x00};  // (USB 2.0 extension, SuperSpeed caps)
    if (R_SUCCEEDED(rc)) rc = usbDsSetBinaryObjectStore(kBos, sizeof kBos);
    if (R_SUCCEEDED(rc)) rc = usbDsRegisterInterface(&g_interface);
    if (R_FAILED(rc)) return rc;
    struct usb_interface_descriptor intf = {
        .bLength = USB_DT_INTERFACE_SIZE, .bDescriptorType = USB_DT_INTERFACE, .bInterfaceNumber = g_interface->interface_index,
        .bAlternateSetting = 0, .bNumEndpoints = 3, .bInterfaceClass = 6, .bInterfaceSubClass = 1, .bInterfaceProtocol = 1, .iInterface = 0,
    };
    struct usb_endpoint_descriptor in = {.bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT, .bEndpointAddress = 0x81,
                                         .bmAttributes = USB_TRANSFER_TYPE_BULK, .wMaxPacketSize = 0x40, .bInterval = 0};
    struct usb_endpoint_descriptor out = in;
    out.bEndpointAddress = 0x01;
    struct usb_endpoint_descriptor event = {.bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT, .bEndpointAddress = 0x82,
                                            .bmAttributes = USB_TRANSFER_TYPE_INTERRUPT, .wMaxPacketSize = 0x1C, .bInterval = 6};
    struct usb_ss_endpoint_companion_descriptor companion = {.bLength = USB_DT_SS_ENDPOINT_COMPANION_SIZE,
                                                             .bDescriptorType = USB_DT_SS_ENDPOINT_COMPANION, .bMaxBurst = 0x0F,
                                                             .bmAttributes = 0, .wBytesPerInterval = 0};
    struct usb_ss_endpoint_companion_descriptor event_companion = companion;
    event_companion.bMaxBurst = 0, event_companion.wBytesPerInterval = 0x1C;
    // (each speed's configuration: full speed's packets of 64 bytes, high speed's of 512, super speed's of 1024 with bursts)
    for (const UsbDeviceSpeed speed : {UsbDeviceSpeed_Full, UsbDeviceSpeed_High, UsbDeviceSpeed_Super}) {
        in.wMaxPacketSize = out.wMaxPacketSize = speed == UsbDeviceSpeed_Full ? 0x40 : speed == UsbDeviceSpeed_High ? 0x200 : 0x400;
        rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &intf, USB_DT_INTERFACE_SIZE);
        if (R_SUCCEEDED(rc)) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &in, USB_DT_ENDPOINT_SIZE);
        if (R_SUCCEEDED(rc) && speed == UsbDeviceSpeed_Super) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &companion, USB_DT_SS_ENDPOINT_COMPANION_SIZE);
        if (R_SUCCEEDED(rc)) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &out, USB_DT_ENDPOINT_SIZE);
        if (R_SUCCEEDED(rc) && speed == UsbDeviceSpeed_Super) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &companion, USB_DT_SS_ENDPOINT_COMPANION_SIZE);
        if (R_SUCCEEDED(rc)) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &event, USB_DT_ENDPOINT_SIZE);
        if (R_SUCCEEDED(rc) && speed == UsbDeviceSpeed_Super) rc = usbDsInterface_AppendConfigurationData(g_interface, speed, &event_companion, USB_DT_SS_ENDPOINT_COMPANION_SIZE);
        if (R_FAILED(rc)) return rc;
    }
    rc = usbDsInterface_RegisterEndpoint(g_interface, &g_in, 0x81);
    if (R_SUCCEEDED(rc)) rc = usbDsInterface_RegisterEndpoint(g_interface, &g_out, 0x01);
    if (R_SUCCEEDED(rc)) rc = usbDsInterface_RegisterEndpoint(g_interface, &g_event, 0x82);
    if (R_SUCCEEDED(rc)) rc = usbDsEndpoint_SetZlt(g_in, true);
    if (R_SUCCEEDED(rc)) rc = usbDsInterface_EnableInterface(g_interface);
    if (R_SUCCEEDED(rc)) rc = usbDsEnable();
    return rc;
}

void Teardown() {
    usbDsExit();  // (the interface and its endpoints with it)
    g_interface = nullptr, g_in = g_out = g_event = nullptr;
}

} // namespace

bool StartUsb(const Options& o, std::string& why) {
    if (g_running) return true;
    const Result rc = Setup();
    if (R_FAILED(rc)) {
        Teardown();
        char text[96];
        std::snprintf(text, sizeof text, "The USB port couldn't be made a device (%x).", rc);
        why = text;
        return false;
    }
    g_stop = false, g_running = true;
    g_thread = std::thread{[o] {
        Usb usb;
        Responder r{usb, o};
        {
            std::lock_guard lock{g_mutex};
            g_responder = &r;
        }
        while (!g_stop) {
            r.Run(&g_stop);  // (ends when a computer goes away: the next one is waited for)
        }
        std::lock_guard lock{g_mutex};
        const Stats s = r.TakeChanged();
        g_stats.sent = s.sent, g_stats.received = s.received, g_stats.changed = g_stats.changed || s.changed;
        g_responder = nullptr;
    }};
    return true;
}

void StopUsb() {
    if (!g_running) return;
    g_stop = true;
    if (g_thread.joinable()) g_thread.join();
    Teardown();
    g_running = false;
}

bool UsbRunning() { return g_running; }

Stats UsbLook(bool take_changed) {
    std::lock_guard lock{g_mutex};
    if (g_responder) {
        const Stats now = take_changed ? g_responder->TakeChanged() : g_responder->Look();
        g_stats.sent = now.sent, g_stats.received = now.received, g_stats.current = now.current;
        g_stats.changed = g_stats.changed || now.changed;
    }
    Stats s = g_stats;
    if (take_changed) g_stats.changed = false;
    return s;
}

#else  // (a computer: no USB device here)

bool StartUsb(const Options&, std::string& why) {
    why = "Only on the console.";
    return false;
}
void StopUsb() {}
bool UsbRunning() { return false; }
Stats UsbLook(bool) { return {}; }

#endif

} // namespace Mtp
