#include "esp32_bluetooth.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include <string.h>

static const char* TAG = "ESP32_BLE";

static Esp32Bluetooth* g_ble_self = NULL;
static uint16_t g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t tx_char_handle = 0;

// Custom Service UUID: 4fafc201-1fb5-459e-8fcc-c5c9c331914b (Reverse byte order for NimBLE)
static const ble_uuid128_t gatt_service_uuid =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f);

// Custom Characteristic UUID: beb5483e-36e1-4688-b7f5-ea07361b26a8
static const ble_uuid128_t gatt_char_uuid =
    BLE_UUID128_INIT(0xa8, 0x26, 0x1b, 0x36, 0x07, 0xea, 0xf5, 0xb7,
                     0x88, 0x46, 0xe1, 0x36, 0x3e, 0x48, 0xb5, 0xbe);

static int gatt_char_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt, void *arg);
static int gap_event_handler(struct ble_gap_event *event, void *arg);

static const struct ble_gatt_svc_def gatt_svr_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &gatt_service_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &gatt_char_uuid.u,
                .access_cb = gatt_char_access_cb,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &tx_char_handle,
            },
            {
                0, // No more characteristics
            }
        },
    },
    {
        0, // No more services
    }
};

static int gatt_char_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    if (g_ble_self == NULL) {
        return BLE_ATT_ERR_UNLIKELY;
    }

    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_WRITE_CHR: {
            uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
            if (len == 0) {
                return 0;
            }
            char* rx_buf = malloc(len + 1);
            if (rx_buf == NULL) {
                return BLE_ATT_ERR_INSUFFICIENT_RES;
            }
            uint16_t out_len = 0;
            ble_hs_mbuf_to_flat(ctxt->om, rx_buf, len, &out_len);
            rx_buf[out_len] = '\0';

            ESP_LOGI(TAG, "BLE Command received: %s", rx_buf);
            if (g_ble_self->cmd_callback) {
                g_ble_self->cmd_callback(g_ble_self->cmd_callback_arg, rx_buf);
            }
            free(rx_buf);
            return 0;
        }
        case BLE_GATT_ACCESS_OP_READ_CHR: {
            const char* dummy = "{\"status\":\"ok\"}";
            os_mbuf_append(ctxt->om, dummy, strlen(dummy));
            return 0;
        }
        default:
            return BLE_ATT_ERR_UNLIKELY;
    }
}

static void start_advertising(void)
{
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;
    int rc;

    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)"Nivelador_ESP32";
    fields.name_len = strlen((char*)fields.name);
    fields.name_is_complete = 1;

    rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "error setting advertisement fields; rc=%d", rc);
        return;
    }

    memset(&adv_params, 0, sizeof(adv_params));
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    
    // Pass gap_event_handler callback to route GAP events
    rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER,
                           &adv_params, gap_event_handler, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "error starting advertisement; rc=%d", rc);
    } else {
        ESP_LOGI(TAG, "BLE Advertising started successfully");
    }
}

static int gap_event_handler(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            ESP_LOGI(TAG, "BLE Client Connected. Handle: %d", event->connect.conn_handle);
            g_conn_handle = event->connect.conn_handle;
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            ESP_LOGI(TAG, "BLE Client Disconnected. Reason: %d", event->disconnect.reason);
            g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            start_advertising();
            break;
        case BLE_GAP_EVENT_SUBSCRIBE:
            ESP_LOGI(TAG, "BLE Client Subscribed to notifies. handle=%d", event->subscribe.conn_handle);
            break;
    }
    return 0;
}

static void ble_host_task(void *param)
{
    ESP_LOGI(TAG, "BLE Host Task running");
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void impl_send_notification(void* ctx, const char* json_str)
{
    Esp32Bluetooth* self = (Esp32Bluetooth*)ctx;
    if (g_conn_handle != BLE_HS_CONN_HANDLE_NONE && self->tx_char_val_handle != 0) {
        struct os_mbuf *om = ble_hs_mbuf_from_flat(json_str, strlen(json_str));
        if (om != NULL) {
            ble_gatts_notify_custom(g_conn_handle, self->tx_char_val_handle, om);
        }
    }
}

static void impl_init(void* ctx, BluetoothCommandCallback callback, void* arg)
{
    Esp32Bluetooth* self = (Esp32Bluetooth*)ctx;
    self->cmd_callback = callback;
    self->cmd_callback_arg = arg;
    g_ble_self = self;

    nimble_port_init();

    // Set GAP device name
    ble_svc_gap_device_name_set("Nivelador_ESP32");

    ble_svc_gap_init();
    ble_svc_gatt_init();

    // Add GATT services Defs
    ble_gatts_count_cfg(gatt_svr_svcs);
    ble_gatts_add_svcs(gatt_svr_svcs);

    // Save actual value handle
    self->tx_char_val_handle = tx_char_handle;

    // Register sync callback
    ble_hs_cfg.sync_cb = start_advertising;
    ble_hs_cfg.gatts_register_cb = NULL;
    ble_hs_cfg.store_status_cb = NULL;

    // Start host thread
    nimble_port_freertos_init(ble_host_task);
    ESP_LOGI(TAG, "BLE Stack Initialized.");
}

void esp32_bluetooth_init(Esp32Bluetooth* self, IBluetooth* out_interface)
{
    self->cmd_callback = NULL;
    self->cmd_callback_arg = NULL;
    self->tx_char_val_handle = 0;

    out_interface->ctx = self;
    out_interface->init = impl_init;
    out_interface->send_notification = impl_send_notification;
}
