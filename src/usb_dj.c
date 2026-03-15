#include "usb_dj.h"
#include "mappings.h"
#include <libusb.h>
#include <stdio.h>
#include <string.h>
#include "log.h"

#define HERCULES_VID    0x06F8
#define HERCULES_PID    0xB105
#define DJ_STATE_SIZE   38
#define POLL_TIMEOUT_MS 20
#define FALLBACK_EP     0x82

/* Init sequence from usb_dj_host.c */
static const struct {
    uint8_t  bm_request_type;
    uint8_t  b_request;
    uint16_t w_value;
    uint16_t w_index;
    uint16_t w_length;
} s_init_sequence[] = {
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x29, 0x0300, 0x0000, 2 },
    { 0xC0, 0x29, 0x0400, 0x0000, 2 },
    { 0xC0, 0x29, 0x0500, 0x0000, 2 },
    { 0xC0, 0x29, 0x0600, 0x0000, 2 },
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x2C, 0x0000, 0x0000, 2 },
    { 0xC0, 0x29, 0x0300, 0x0000, 2 },
    { 0xC0, 0x29, 0x0400, 0x0000, 2 },
    { 0xC0, 0x29, 0x0500, 0x0000, 2 },
    { 0xC0, 0x29, 0x0600, 0x0000, 2 },
    { 0xC0, 0x29, 0x0200, 0x0000, 2 },
    { 0x02, 0x01, 0x0000, 0x0082, 0 },
    { 0x40, 0x27, 0x0000, 0x0000, 0 },
};

#define INIT_SEQ_LEN (sizeof(s_init_sequence) / sizeof(s_init_sequence[0]))

static libusb_context       *s_ctx    = NULL;
static libusb_device_handle *s_dev    = NULL;
static uint8_t               s_ep_in  = FALLBACK_EP;
static uint8_t               s_ep_out = 0;
static usb_dj_callback_t     s_cb     = NULL;

static uint8_t s_state[DJ_STATE_SIZE];
static uint8_t s_old_state[DJ_STATE_SIZE];
static int     s_first_read = 1;

/* Find bulk/interrupt endpoints from config descriptor */
static int find_endpoints(void) {
    struct libusb_config_descriptor *config = NULL;
    libusb_device *dev = libusb_get_device(s_dev);
    int found_in = 0;

    if (libusb_get_active_config_descriptor(dev, &config) != 0)
        return -1;

    for (int i = 0; i < config->bNumInterfaces; i++) {
        const struct libusb_interface *iface = &config->interface[i];
        for (int j = 0; j < iface->num_altsetting; j++) {
            const struct libusb_interface_descriptor *alt = &iface->altsetting[j];
            for (int k = 0; k < alt->bNumEndpoints; k++) {
                const struct libusb_endpoint_descriptor *ep = &alt->endpoint[k];
                uint8_t dir  = ep->bEndpointAddress & 0x80;
                uint8_t type = ep->bmAttributes & 0x03;
                if (type != LIBUSB_TRANSFER_TYPE_BULK &&
                    type != LIBUSB_TRANSFER_TYPE_INTERRUPT)
                    continue;

                LOG("USB: found EP 0x%02X (%s %s, MPS=%d)\n",
                    ep->bEndpointAddress,
                    dir ? "IN" : "OUT",
                    type == LIBUSB_TRANSFER_TYPE_BULK ? "Bulk" : "Interrupt",
                    ep->wMaxPacketSize);

                if (dir == LIBUSB_ENDPOINT_IN && !found_in) {
                    s_ep_in = ep->bEndpointAddress;
                    found_in = 1;
                } else if (dir == LIBUSB_ENDPOINT_OUT && !s_ep_out) {
                    s_ep_out = ep->bEndpointAddress;
                }
            }
        }
    }

    libusb_free_config_descriptor(config);

    if (!found_in) {
        LOG("USB: no IN endpoint found, using fallback 0x%02X\n", FALLBACK_EP);
        s_ep_in = FALLBACK_EP;
    }
    if (!s_ep_out)
        LOG("USB: no OUT endpoint found (LEDs unavailable)\n");

    return 0;
}

/* Run the vendor-specific init sequence */
static int run_init_sequence(void) {
    uint8_t buf[2];

    LOG("USB: running init sequence (%d commands)...\n", (int)INIT_SEQ_LEN);

    for (int i = 0; i < (int)INIT_SEQ_LEN; i++) {
        int ret = libusb_control_transfer(
            s_dev,
            s_init_sequence[i].bm_request_type,
            s_init_sequence[i].b_request,
            s_init_sequence[i].w_value,
            s_init_sequence[i].w_index,
            s_init_sequence[i].w_length > 0 ? buf : NULL,
            s_init_sequence[i].w_length,
            2000);

        if (ret < 0) {
            /* CLEAR_FEATURE(ENDPOINT_HALT) may fail if EP doesn't match — not fatal */
            if (s_init_sequence[i].bm_request_type == 0x02 &&
                s_init_sequence[i].b_request == 0x01) {
                fprintf(stderr, "USB: init cmd %d/%d (CLEAR_FEATURE) failed: %s (ignored)\n",
                        i + 1, (int)INIT_SEQ_LEN, libusb_error_name(ret));
            } else {
                fprintf(stderr, "USB: init cmd %d/%d failed: %s\n",
                        i + 1, (int)INIT_SEQ_LEN, libusb_error_name(ret));
                return -1;
            }
        }

        if ((s_init_sequence[i].bm_request_type & 0x80) &&
            s_init_sequence[i].w_length > 0) {
            LOG("USB: init %d/%d response: %02X %02X\n",
                i + 1, (int)INIT_SEQ_LEN, buf[0], buf[1]);
        }
    }

    LOG("USB: init sequence complete\n");
    return 0;
}

int usb_dj_init(usb_dj_callback_t cb) {
    s_cb = cb;

    int ret = libusb_init(&s_ctx);
    if (ret != 0) {
        fprintf(stderr, "USB: libusb_init failed: %s\n", libusb_error_name(ret));
        return -1;
    }

    s_dev = libusb_open_device_with_vid_pid(s_ctx, HERCULES_VID, HERCULES_PID);
    if (!s_dev) {
        fprintf(stderr, "USB: device %04X:%04X not found\n", HERCULES_VID, HERCULES_PID);
        libusb_exit(s_ctx);
        s_ctx = NULL;
        return -1;
    }

    LOG("USB: found Hercules DJ Console MP3 e2\n");

    /* Detach kernel driver (ignore NOT_SUPPORTED on Windows) */
    ret = libusb_detach_kernel_driver(s_dev, 0);
    if (ret != 0 && ret != LIBUSB_ERROR_NOT_SUPPORTED && ret != LIBUSB_ERROR_NOT_FOUND)
        fprintf(stderr, "USB: detach_kernel_driver: %s\n", libusb_error_name(ret));

    ret = libusb_set_configuration(s_dev, 1);
    if (ret != 0 && ret != LIBUSB_ERROR_BUSY) {
        fprintf(stderr, "USB: set_configuration failed: %s\n", libusb_error_name(ret));
        goto fail;
    }

    ret = libusb_claim_interface(s_dev, 0);
    if (ret != 0) {
        fprintf(stderr, "USB: claim_interface 0 failed: %s\n", libusb_error_name(ret));
        goto fail;
    }

    /* Interface 1 has the bulk OUT endpoint for LED control */
    ret = libusb_claim_interface(s_dev, 1);
    if (ret != 0 && ret != LIBUSB_ERROR_NOT_FOUND)
        fprintf(stderr, "USB: claim_interface 1: %s (LEDs may not work)\n",
                libusb_error_name(ret));

    if (find_endpoints() != 0)
        goto fail;

    if (run_init_sequence() != 0)
        goto fail;

    memset(s_state, 0, DJ_STATE_SIZE);
    memset(s_old_state, 0, DJ_STATE_SIZE);
    s_first_read = 1;

    LOG("USB: ready (%d controls mapped)\n", NUM_CONTROLS);
    return 0;

fail:
    libusb_close(s_dev);
    s_dev = NULL;
    libusb_exit(s_ctx);
    s_ctx = NULL;
    return -1;
}

int usb_dj_poll(void) {
    uint8_t buf[64];
    int transferred = 0;

    int ret = libusb_bulk_transfer(s_dev, s_ep_in, buf, sizeof(buf),
                                   &transferred, POLL_TIMEOUT_MS);

    if (ret == LIBUSB_ERROR_TIMEOUT)
        return 0;   /* normal, no data ready */

    if (ret != 0) {
        fprintf(stderr, "USB: bulk read error: %s\n", libusb_error_name(ret));
        return -1;
    }

    if (transferred < DJ_STATE_SIZE)
        return 0;

    memcpy(s_state, buf, DJ_STATE_SIZE);

    /* Skip diff on first read (just capture baseline) */
    if (s_first_read) {
        memcpy(s_old_state, s_state, DJ_STATE_SIZE);
        s_first_read = 0;
        return 0;
    }

    /* Diff state and fire callbacks */
    if (s_cb) {
        for (int i = 0; i < NUM_CONTROLS; i++) {
            const control_mapping_t *m = &g_control_table[i];

            uint8_t old_val = s_old_state[m->byte_offset] & m->byte_mask;
            uint8_t new_val = s_state[m->byte_offset] & m->byte_mask;

            if (m->type == CTRL_BUTTON) {
                old_val = old_val ? 1 : 0;
                new_val = new_val ? 1 : 0;
            }

            if (new_val != old_val) {
                s_cb(i, m->type, old_val, new_val);
            }
        }
    }

    memcpy(s_old_state, s_state, DJ_STATE_SIZE);
    return 0;
}

int usb_dj_send(const uint8_t *data, int len) {
    if (!s_dev || !s_ep_out) return -1;
    int transferred = 0;
    int ret = libusb_bulk_transfer(s_dev, s_ep_out,
                                    (uint8_t *)data, len,
                                    &transferred, 1000);
    if (ret != 0) {
        fprintf(stderr, "USB: bulk write error: %s\n", libusb_error_name(ret));
        return -1;
    }
    return 0;
}

void usb_dj_close(void) {
    if (s_dev) {
        libusb_release_interface(s_dev, 1);
        libusb_release_interface(s_dev, 0);
        libusb_close(s_dev);
        s_dev = NULL;
    }
    if (s_ctx) {
        libusb_exit(s_ctx);
        s_ctx = NULL;
    }
}
